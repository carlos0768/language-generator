#include "lang/EvolutionEngine.h"

#include <algorithm>
#include <future>
#include <set>
#include <thread>

#include "lang/GrammarCoupling.h"
#include "lang/Phonemes.h"
#include "lang/Rng.h"
#include "lang/RuleApply.h"
#include "lang/RuleLibrary.h"

namespace lang {
namespace {

// ---------------------------------------------------------------------------
// Tree planning. The full branching topology (which language splits at which
// generation) is decided up front from a dedicated RNG stream, so it is a
// pure function of (seed, config). Branch content simulation then never
// interacts across branches, which makes parallel execution trivially
// deterministic.
// ---------------------------------------------------------------------------

struct PlanNode {
  LanguageId id = 0;
  std::optional<LanguageId> parent;
  Generation birthGen = 0;
  Generation endGen = 0;
  std::vector<LanguageId> children;
  std::string name;
};

std::string baseName(const std::string& rootName) {
  constexpr const char* kPrefix = "Proto-";
  if (rootName.rfind(kPrefix, 0) == 0) return rootName.substr(6);
  return rootName;
}

std::string synthesizeName(Rng& rng) {
  static constexpr const char* kOnsets[] = {"N", "S",  "R", "L", "M",
                                            "T", "K",  "D", "V", "B"};
  static constexpr const char* kVowels[] = {"a", "o", "e", "i", "u"};
  static constexpr const char* kCodas[] = {"n", "r", "l", "s", ""};
  static constexpr const char* kSuffix[] = {"ian", "ish", "ic", "ese"};
  std::string s;
  s += kOnsets[rng.below(10)];
  s += kVowels[rng.below(5)];
  s += kCodas[rng.below(5)];
  s += kSuffix[rng.below(4)];
  return s;
}

std::vector<PlanNode> planTree(const SimulationConfig& cfg,
                               const std::string& rootName) {
  std::vector<PlanNode> nodes;
  PlanNode root;
  root.id = 0;
  root.birthGen = 0;
  root.endGen = cfg.generations;
  root.name = rootName;
  nodes.push_back(root);

  if (!cfg.enableBranching || cfg.maxLanguages <= 1 || cfg.generations < 4)
    return nodes;

  Rng rng(Rng::mix(cfg.seed, 0x7EE501AB));
  const bool ja = cfg.descLanguage == DescLang::Japanese;
  static constexpr const char* kDirections[] = {"Northern", "Southern",
                                                "Eastern", "Western"};
  static constexpr const char* kDirectionsJa[] = {"北", "南", "東", "西"};
  const std::string base = baseName(rootName);
  // Do not split so late that descendants have no time to diverge.
  const Generation latestSplit =
      cfg.generations - std::max<Generation>(4, cfg.generations / 10);

  auto splitNode = [&](LanguageId id, Generation g) {
    for (int c = 0; c < 2; ++c) {
      PlanNode child;
      child.id = static_cast<LanguageId>(nodes.size());
      child.parent = id;
      child.birthGen = g;
      child.endGen = cfg.generations;
      if (!nodes[id].parent.has_value()) {
        // First-level splits get directional names (PRD 15 example);
        // Japanese mode composes them natively (北日本語, 南英語, ...).
        std::size_t dir = nodes[id].children.size() % 4;
        child.name = ja ? std::string(kDirectionsJa[dir]) + base
                        : std::string(kDirections[dir]) + "-" + base;
      } else {
        child.name = synthesizeName(rng);
      }
      nodes[id].children.push_back(child.id);
      nodes.push_back(child);
    }
    nodes[id].endGen = g;
  };

  for (Generation g = 2; g <= latestSplit; ++g) {
    // Snapshot of current leaves; iterate in id order (deterministic).
    std::vector<LanguageId> leaves;
    for (const PlanNode& n : nodes)
      if (n.children.empty() && n.birthGen < g) leaves.push_back(n.id);
    for (LanguageId id : leaves) {
      // Each binary split adds 2 nodes, so leaf count == (total + 1) / 2.
      if ((nodes.size() + 1) / 2 >= cfg.maxLanguages) break;
      if (rng.chance(cfg.branchingRate)) splitNode(id, g);
    }
    if ((nodes.size() + 1) / 2 >= cfg.maxLanguages) break;
  }

  // Guarantee at least one split so branching configs always branch.
  if (nodes.size() == 1) splitNode(0, std::max<Generation>(2, cfg.generations / 2));

  return nodes;
}

// ---------------------------------------------------------------------------
// Branch simulation. All randomness comes from a branch RNG seeded purely
// from (root seed, language id, birth generation): the stream is independent
// of sibling branches and thread scheduling.
// ---------------------------------------------------------------------------

struct ActiveRule {
  SoundChangeRule rule;  // rule.id holds the branch-LOCAL rule index
  // (threshold, meaning) sorted ascending by threshold: most frequent words
  // adopt first (PRD 10 lexical diffusion).
  std::vector<std::pair<float, MeaningId>> pending;
  std::size_t nextIdx = 0;
  bool appliedToEndings = false;
  std::uint32_t activationEventLocal = 0;
};

// Result of simulating one branch, with branch-local rule/event indices;
// merged and remapped to global ids afterwards.
struct BranchOutput {
  LanguageNode node;
  std::vector<SoundChangeRule> rules;
  std::vector<EvolutionEvent> events;  // ids/causes are local indices
};

class BranchSimulator {
 public:
  BranchSimulator(const PlanNode& plan, Language start,
                  const SimulationConfig& cfg)
      : plan_(plan),
        cfg_(cfg),
        lang_(std::move(start)),
        rng_(Rng::mix(cfg.seed, Rng::mix(plan.id, plan.birthGen, 0xB4A2C43F))) {
    lang_.id = plan_.id;
    lang_.name = plan_.name;
    lang_.birthGen = plan_.birthGen;
    node_.id = plan_.id;
    node_.name = plan_.name;
    node_.parent = plan_.parent;
    node_.birthGen = plan_.birthGen;
    node_.endGen = plan_.endGen;
    node_.children = plan_.children;

    // Incremental phoneme usage counts: recomputing the active inventory by
    // scanning 10k words every generation would dominate the runtime
    // (PRD 29). Counts are updated at each form change instead.
    phonemeCount_.assign(0x10000, 0);
    for (const LexicalEntry& e : lang_.lexicon.entries()) countForm(e.form, 1);
    for (const Paradigm& p : lang_.grammar.caseSystem.paradigms)
      for (GCase c : lang_.grammar.caseSystem.cases)
        countForm(p.endings[static_cast<std::size_t>(c)], 1);
    prevInventory_ = activeFromCounts();

    // Fixed per-word replacement weights (rarity^2), cumulative for O(log n)
    // weighted sampling.
    replacementCum_.reserve(lang_.lexicon.size());
    double acc = 0.0;
    for (const LexicalEntry& e : lang_.lexicon.entries()) {
      double rarity = 1.05 - static_cast<double>(e.frequency);
      acc += rarity * rarity;
      replacementCum_.push_back(acc);
    }
  }

  BranchOutput run() {
    const bool isRoot = !plan_.parent.has_value();
    if (isRoot) seedRootHistory();

    for (Generation g = plan_.birthGen; g < plan_.endGen; ++g) {
      stepGeneration(g);
    }

    if (!node_.children.empty()) {
      // The split itself is recorded on the parent (PRD 15).
      std::string desc = ja() ? "言語 " + lang_.name + " が分岐した"
                              : "Language " + lang_.name + " split";
      addEvent(EventType::LanguageSplit, plan_.endGen, kNoRule, {}, desc);
    }

    node_.finalState = lang_;
    BranchOutput out;
    out.node = std::move(node_);
    out.rules = std::move(retiredRules_);  // holds every instantiated rule
    out.events = std::move(events_);
    return out;
  }

  const Language& language() const { return lang_; }

 private:
  void seedRootHistory() {
    // Root history starts with explicit initial states so that all
    // "state at generation G" queries terminate at the root.
    for (const LexicalEntry& e : lang_.lexicon.entries()) {
      DerivationTimeline tl;
      tl.meaning = e.meaning;
      tl.steps.push_back({plan_.birthGen, kNoRule, e.form,
                          ja() ? "初期形" : "initial form"});
      node_.wordTimelines.push_back(std::move(tl));
    }
    GrammarSnapshot snap;
    snap.gen = plan_.birthGen;
    snap.grammar = lang_.grammar;
    snap.explanation = ja() ? "初期文法" : "initial grammar";
    node_.grammarSnapshots.push_back(std::move(snap));

    InventoryDelta delta;
    delta.gen = plan_.birthGen;
    delta.inventory = prevInventory_;
    delta.added = prevInventory_;
    node_.inventoryDeltas.push_back(std::move(delta));
  }

  void stepGeneration(Generation g) {
    grammarDirty_ = false;
    grammarExplanation_.clear();

    maybeInstantiateRule(g);
    adoptRules(g);
    erodeEndings(g);
    checkCaseHomophony(g);
    maybeShiftWordOrder(g);
    stepGrammaticalization(g);
    lexicalReplacement(g);
    diffInventory(g);

    if (grammarDirty_) {
      GrammarSnapshot snap;
      snap.gen = g;
      snap.grammar = lang_.grammar;
      snap.explanation = grammarExplanation_;
      node_.grammarSnapshots.push_back(std::move(snap));
    }

    // Retire finished rules.
    for (auto it = active_.begin(); it != active_.end();) {
      bool exhausted = it->nextIdx >= it->pending.size();
      bool expired = g >= it->rule.endGen;
      if (exhausted || expired) {
        it = active_.erase(it);
      } else {
        ++it;
      }
    }
  }

  // -- events ---------------------------------------------------------------

  std::uint32_t addEvent(EventType type, Generation g, RuleId localRule,
                         std::vector<EventId> localCauses, std::string desc) {
    EvolutionEvent e;
    e.id = static_cast<EventId>(events_.size());  // local index
    e.type = type;
    e.generation = g;
    e.language = plan_.id;
    e.rule = localRule;
    e.causes = std::move(localCauses);
    e.description = std::move(desc);
    events_.push_back(std::move(e));
    return static_cast<std::uint32_t>(events_.size() - 1);
  }

  bool ja() const { return cfg_.descLanguage == DescLang::Japanese; }
  DescLang lang() const { return cfg_.descLanguage; }

  // -- sound change ---------------------------------------------------------

  void maybeInstantiateRule(Generation g) {
    // soundChangeRate 1.0 ~= one new rule every ~9 generations.
    if (!rng_.chance(cfg_.soundChangeRate * 0.11)) return;
    auto cat = library_.sampleCategory(cfg_, rng_);
    if (!cat) return;
    std::vector<PhonemeId> inv = activeFromCounts();
    auto maybeRule = library_.instantiate(*cat, inv, rng_, lang());
    if (!maybeRule) return;

    ActiveRule ar;
    ar.rule = std::move(*maybeRule);
    // Local rule index == position in retiredRules_, which stores every rule
    // ever instantiated in this branch in creation order.
    ar.rule.id = static_cast<RuleId>(retiredRules_.size());
    ar.rule.startGen = g;
    ar.rule.endGen = g + 40 + rng_.below(80);

    // Eligible words, most frequent first (frequent words adopt reductive
    // changes earliest); threshold rank maps onto the S-curve.
    std::vector<const LexicalEntry*> eligible;
    for (const LexicalEntry& e : lang_.lexicon.entries()) {
      if (!matchSites(e.form, ar.rule).empty()) eligible.push_back(&e);
    }
    std::stable_sort(eligible.begin(), eligible.end(),
                     [](const LexicalEntry* a, const LexicalEntry* b) {
                       if (a->frequency != b->frequency)
                         return a->frequency > b->frequency;
                       return a->meaning < b->meaning;
                     });
    const std::size_t n = eligible.size();
    ar.pending.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
      float jitter = static_cast<float>(rng_.unit()) * 0.9f;
      float threshold =
          (static_cast<float>(i) + 0.05f + jitter) / static_cast<float>(n);
      ar.pending.emplace_back(threshold, eligible[i]->meaning);
    }
    std::stable_sort(ar.pending.begin(), ar.pending.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });

    bool endingsMatch = false;
    for (const Paradigm& p : lang_.grammar.caseSystem.paradigms) {
      for (GCase c : lang_.grammar.caseSystem.cases) {
        const PhonemicForm& ending = p.endings[static_cast<std::size_t>(c)];
        if (!ending.empty() && !matchSites(ending, ar.rule, true).empty()) {
          endingsMatch = true;
          break;
        }
      }
      if (endingsMatch) break;
    }
    if (ar.pending.empty() && !endingsMatch) return;  // rule would never fire

    ar.activationEventLocal = addEvent(
        EventType::SoundChange, g, ar.rule.id, {},
        ja() ? "音変化(" + std::string(categoryName(ar.rule.category, lang())) +
                   "): " + ar.rule.description
             : "Sound change (" +
                   std::string(categoryName(ar.rule.category)) + "): " +
                   ar.rule.description);
    // Keep the definitive copy of the rule; ActiveRule keeps a working copy.
    retiredRules_.push_back(ar.rule);
    active_.push_back(std::move(ar));
  }

  void adoptRules(Generation g) {
    for (ActiveRule& ar : active_) {
      double adoption = ar.rule.diffusion.adoptionAt(g - ar.rule.startGen);
      while (ar.nextIdx < ar.pending.size() &&
             ar.pending[ar.nextIdx].first <= adoption) {
        MeaningId meaning = ar.pending[ar.nextIdx].second;
        ++ar.nextIdx;
        LexicalEntry* entry = lang_.lexicon.find(meaning);
        if (!entry) continue;  // replaced meanwhile
        RuleApplication app = applyRule(entry->form, ar.rule);
        if (!app.changed) continue;  // bled by an earlier change
        countForm(entry->form, -1);
        entry->form = app.result;
        countForm(entry->form, 1);
        recordStep(meaning, g, ar.rule.id, entry->form, "");
      }
    }
  }

  void erodeEndings(Generation) {
    for (ActiveRule& ar : active_) {
      if (ar.appliedToEndings) continue;
      // Endings behave like maximally frequent items: they adopt as soon as
      // the rule starts spreading.
      ar.appliedToEndings = true;
      bool changed = false;
      for (Paradigm& p : lang_.grammar.caseSystem.paradigms) {
        for (GCase c : lang_.grammar.caseSystem.cases) {
          PhonemicForm& ending = p.endings[static_cast<std::size_t>(c)];
          if (ending.empty()) continue;
          RuleApplication app = applyRule(ending, ar.rule, true);
          if (app.changed) {
            countForm(ending, -1);
            ending = app.result;
            countForm(ending, 1);
            changed = true;
          }
        }
      }
      if (changed) {
        grammarDirty_ = true;
        appendExplanation(
            ja() ? "音変化により格語尾が侵食された(" + ar.rule.description +
                       ")。"
                 : "Case endings eroded by sound change (" +
                       ar.rule.description + ").");
        recentEndingChangeEvents_.push_back(ar.activationEventLocal);
      }
    }
  }

  // -- grammar coupling -----------------------------------------------------

  void checkCaseHomophony(Generation g) {
    CaseSystem& cs = lang_.grammar.caseSystem;
    if (cs.cases.size() < 2) {
      maybeLoseCaseSystem(g);
      return;
    }
    HomophonyAnalysis an = analyzeHomophony(cs);

    for (const auto& [loser, winner] : an.fullPairs) {
      if (!cs.hasCase(loser) || !cs.hasCase(winner)) continue;
      mergeCase(cs, loser, winner);
      std::string desc =
          ja() ? std::string("格の融合: ") + caseName(loser, lang()) +
                     "の語尾が" + caseName(winner, lang()) +
                     "と音韻的に同形になったため、" + caseName(loser, lang()) +
                     "が" + caseName(winner, lang()) + "に融合した"
               : std::string("Case merger: the ") + caseName(loser) +
                     " merged into the " + caseName(winner) +
                     " because their endings became phonologically identical";
      std::uint32_t ev =
          addEvent(EventType::CaseLoss, g, kNoRule,
                   dedupCauses(recentEndingChangeEvents_), desc);
      caseLossEventsLocal_.push_back(ev);
      grammarDirty_ = true;
      appendExplanation(desc + (ja() ? "\u3002" : "."));
    }

    // Partial homophony: merger under analogical pressure, probabilistic.
    for (const auto& [loser, winner] : an.partialPairs) {
      if (!cs.hasCase(loser) || !cs.hasCase(winner)) continue;
      if (!rng_.chance(cfg_.grammarChangeRate * 0.02)) continue;
      mergeCase(cs, loser, winner);
      std::string desc =
          ja() ? std::string("格の融合: 多くの語形変化クラスで語尾が同形に") +
                     "なったため、" + caseName(loser, lang()) + "が" +
                     caseName(winner, lang()) + "に融合した"
               : std::string("Case merger: the ") + caseName(loser) +
                     " merged into the " + caseName(winner) +
                     " after their endings became identical in most "
                     "declensions";
      std::uint32_t ev =
          addEvent(EventType::CaseLoss, g, kNoRule,
                   dedupCauses(recentEndingChangeEvents_), desc);
      caseLossEventsLocal_.push_back(ev);
      grammarDirty_ = true;
      appendExplanation(desc + (ja() ? "\u3002" : "."));
    }

    maybeLoseCaseSystem(g);
  }

  void maybeLoseCaseSystem(Generation g) {
    CaseSystem& cs = lang_.grammar.caseSystem;
    if (!caseSystemExhausted(cs)) return;
    std::string desc =
        ja() ? "格体系の消失: 最後に残った格がどの語形変化クラスでも"
               "標示されなくなった"
             : "Case system lost: the last remaining case is no longer "
               "marked on any declension";
    std::uint32_t ev = addEvent(EventType::CaseLoss, g, kNoRule,
                                dedupCauses(recentEndingChangeEvents_), desc);
    caseLossEventsLocal_.push_back(ev);
    cs.cases.clear();
    grammarDirty_ = true;
    appendExplanation(desc + (ja() ? "\u3002" : "."));
  }

  void maybeShiftWordOrder(Generation g) {
    // PRD 12/23: rich case marking licenses flexible order; when erosion
    // leaves <= 2 distinct cases, ambiguity pushes toward fixed SVO.
    Grammar& gr = lang_.grammar;
    if (gr.wordOrder == WordOrder::SVO) return;
    std::size_t cases = gr.caseSystem.cases.size();
    if (cases > 2) return;
    double pressure = cases == 0 ? 3.0 : cases == 1 ? 2.0 : 1.0;
    if (!rng_.chance(cfg_.grammarChangeRate * 0.010 * pressure)) return;

    WordOrder old = gr.wordOrder;
    gr.wordOrder = WordOrder::SVO;
    std::string desc =
        ja() ? std::string("語順が") + wordOrderName(old) +
                   "からSVOに変化: 格の区別が弱まり、文法関係を示すために"
                   "固定語順が必要になった"
             : std::string("Word order shifted from ") + wordOrderName(old) +
                   " to SVO: case distinctions weakened until fixed "
                   "constituent order became necessary to mark grammatical "
                   "roles";
    addEvent(EventType::WordOrderShift, g, kNoRule,
             dedupCauses(caseLossEventsLocal_), desc);
    grammarDirty_ = true;
    appendExplanation(desc + (ja() ? "\u3002" : "."));
  }

  void stepGrammaticalization(Generation g) {
    for (GrammaticalizationChain& chain : lang_.chains) {
      if (chain.stage == GrammaticalizationStage::Fossilized) continue;
      LexicalEntry* src = lang_.lexicon.find(chain.source);
      if (!src) continue;
      if (!rng_.chance(cfg_.grammarChangeRate * 0.012)) continue;

      chain.stage =
          static_cast<GrammaticalizationStage>(static_cast<int>(chain.stage) + 1);
      chain.lastAdvancedGen = g;

      const char* article =
          chain.target == GrammaticalizationTarget::IndefiniteArticle ? "an "
                                                                      : "a ";
      std::string desc =
          ja() ? "文法化: '" + src->gloss + "' (" + formToString(src->form) +
                     ") が" +
                     grammaticalizationStageName(chain.stage, lang()) +
                     "の段階に進んだ(" +
                     grammaticalizationTargetName(chain.target, lang()) +
                     "への発達過程)"
               : "Grammaticalization: '" + src->gloss + "' (" +
                     formToString(src->form) + ") advanced to " +
                     grammaticalizationStageName(chain.stage) +
                     " on its way to becoming " + article +
                     grammaticalizationTargetName(chain.target);
      std::uint32_t ev =
          addEvent(EventType::Grammaticalization, g, kNoRule, {}, desc);
      (void)ev;
      grammarDirty_ = true;
      appendExplanation(desc + (ja() ? "\u3002" : "."));

      // Grammar effects when the item becomes a function word (PRD 14).
      if (chain.stage == GrammaticalizationStage::FunctionWord) {
        applyGrammaticalizationEffect(chain);
      }

      // Phonological reduction accompanies advanced grammaticalization.
      if (chain.stage >= GrammaticalizationStage::Particle &&
          src->form.size() > 1) {
        PhonemicForm reduced = src->form;
        reduced.pop_back();
        if (!reduced.empty() && reduced != src->form) {
          countForm(src->form, -1);
          src->form = reduced;
          countForm(src->form, 1);
          recordStep(src->meaning, g, kNoRule, reduced,
                     ja() ? "文法化に伴う音形の縮約"
                          : "phonological reduction under grammaticalization");
        }
      }
    }
  }

  void applyGrammaticalizationEffect(const GrammaticalizationChain& chain) {
    Grammar& gr = lang_.grammar;
    switch (chain.target) {
      case GrammaticalizationTarget::DefiniteArticle:
        gr.articleSystem =
            (gr.articleSystem == ArticleSystem::IndefiniteOnly ||
             gr.articleSystem == ArticleSystem::Both)
                ? ArticleSystem::Both
                : ArticleSystem::DefiniteOnly;
        break;
      case GrammaticalizationTarget::IndefiniteArticle:
        gr.articleSystem =
            (gr.articleSystem == ArticleSystem::DefiniteOnly ||
             gr.articleSystem == ArticleSystem::Both)
                ? ArticleSystem::Both
                : ArticleSystem::IndefiniteOnly;
        break;
      case GrammaticalizationTarget::FutureMarker:
        gr.tenseSystem = TenseSystem::PresentPastFuture;
        break;
    }
  }

  // -- lexicon --------------------------------------------------------------

  void lexicalReplacement(Generation g) {
    if (cfg_.lexicalReplacementRate <= 0.0 || replacementCum_.empty()) return;
    // Number of replacements this generation ~ Poisson(lambda); rare words
    // are replaced far more readily than core vocabulary (rarity^2 weights
    // protect basic words like 'father', 'water'). Sampling a count first
    // instead of a Bernoulli draw per word keeps 10k-word simulations fast.
    double lambda =
        cfg_.lexicalReplacementRate * 6.0e-4 * replacementCum_.back();
    std::uint32_t k = samplePoisson(lambda);
    if (k == 0) return;

    std::vector<PhonemeId> consonants, vowels;
    for (std::uint32_t id = 0; id < 0x10000; ++id) {
      if (phonemeCount_[id] == 0) continue;
      (isVowel(static_cast<PhonemeId>(id)) ? vowels : consonants)
          .push_back(static_cast<PhonemeId>(id));
    }
    if (consonants.empty() || vowels.empty()) return;

    for (std::uint32_t i = 0; i < k; ++i) {
      // Weighted pick by rarity^2 via the cumulative table.
      double x = rng_.unit() * replacementCum_.back();
      auto it = std::upper_bound(replacementCum_.begin(),
                                 replacementCum_.end(), x);
      std::size_t idx = static_cast<std::size_t>(
          std::distance(replacementCum_.begin(), it));
      if (idx >= lang_.lexicon.size()) idx = lang_.lexicon.size() - 1;
      LexicalEntry& e = lang_.lexicon.entries()[idx];

      PhonemicForm neo = coinWord(consonants, vowels);
      if (neo == e.form) continue;
      std::string desc =
          ja() ? "語彙置換: '" + e.gloss + "' " + formToString(e.form) +
                     " が " + formToString(neo) + " に置き換わった"
               : "Word replacement: '" + e.gloss + "' " +
                     formToString(e.form) + " was replaced by " +
                     formToString(neo);
      countForm(e.form, -1);
      e.form = neo;
      countForm(e.form, 1);
      addEvent(EventType::WordReplacement, g, kNoRule, {}, desc);
      recordStep(e.meaning, g, kNoRule, e.form,
                 ja() ? "語彙置換" : "lexical replacement");
    }
  }

  std::uint32_t samplePoisson(double lambda) {
    if (lambda <= 0.0) return 0;
    // Knuth's method; lambda here is far below 1, so this is a couple of
    // unit() draws in the common case.
    double limit = std::exp(-lambda);
    double p = 1.0;
    std::uint32_t k = 0;
    do {
      ++k;
      p *= rng_.unit();
    } while (p > limit);
    return k - 1;
  }

  PhonemicForm coinWord(const std::vector<PhonemeId>& consonants,
                        const std::vector<PhonemeId>& vowels) {
    PhonemicForm form;
    std::uint32_t syllables = 1 + rng_.below(2);
    for (std::uint32_t s = 0; s < syllables; ++s) {
      form.push_back(consonants[rng_.below(
          static_cast<std::uint32_t>(consonants.size()))]);
      form.push_back(
          vowels[rng_.below(static_cast<std::uint32_t>(vowels.size()))]);
      if (rng_.chance(0.25)) {
        form.push_back(consonants[rng_.below(
            static_cast<std::uint32_t>(consonants.size()))]);
      }
    }
    return form;
  }

  // -- inventory ------------------------------------------------------------

  void diffInventory(Generation g) {
    if (!inventoryDirty_) return;
    inventoryDirty_ = false;
    std::vector<PhonemeId> now = activeFromCounts();
    if (now == prevInventory_) return;

    std::vector<PhonemeId> added, removed;
    std::set_difference(now.begin(), now.end(), prevInventory_.begin(),
                        prevInventory_.end(), std::back_inserter(added));
    std::set_difference(prevInventory_.begin(), prevInventory_.end(),
                        now.begin(), now.end(), std::back_inserter(removed));

    if (!added.empty()) {
      std::string desc = ja() ? "新しい音素: " : "New phonemes: ";
      for (std::size_t i = 0; i < added.size(); ++i) {
        if (i) desc += ", ";
        desc += "/" + ipaSymbol(added[i]) + "/";
      }
      addEvent(EventType::PhonemeCreation, g, kNoRule, {}, desc);
    }
    if (!removed.empty()) {
      std::string desc = ja() ? "消失した音素: " : "Lost phonemes: ";
      for (std::size_t i = 0; i < removed.size(); ++i) {
        if (i) desc += ", ";
        desc += "/" + ipaSymbol(removed[i]) + "/";
      }
      addEvent(EventType::PhonemeLoss, g, kNoRule, {}, desc);
    }

    InventoryDelta delta;
    delta.gen = g;
    delta.added = std::move(added);
    delta.removed = std::move(removed);
    delta.inventory = now;
    node_.inventoryDeltas.push_back(std::move(delta));
    prevInventory_ = std::move(now);
  }

  // -- bookkeeping ----------------------------------------------------------

  void countForm(const PhonemicForm& form, int delta) {
    for (PhonemeId id : form) {
      std::uint32_t& c = phonemeCount_[id];
      if (delta > 0) {
        if (c++ == 0) inventoryDirty_ = true;
      } else {
        if (--c == 0) inventoryDirty_ = true;
      }
    }
  }

  std::vector<PhonemeId> activeFromCounts() const {
    std::vector<PhonemeId> out;
    for (std::uint32_t id = 0; id < 0x10000; ++id) {
      if (phonemeCount_[id] > 0) out.push_back(static_cast<PhonemeId>(id));
    }
    return out;
  }

  void recordStep(MeaningId meaning, Generation g, RuleId localRule,
                  const PhonemicForm& result, std::string note) {
    auto it = std::lower_bound(
        node_.wordTimelines.begin(), node_.wordTimelines.end(), meaning,
        [](const DerivationTimeline& tl, MeaningId m) { return tl.meaning < m; });
    if (it == node_.wordTimelines.end() || it->meaning != meaning) {
      DerivationTimeline tl;
      tl.meaning = meaning;
      it = node_.wordTimelines.insert(it, std::move(tl));
    }
    it->steps.push_back({g, localRule, result, std::move(note)});
  }

  static std::vector<EventId> dedupCauses(const std::vector<EventId>& in) {
    std::vector<EventId> out = in;
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
  }

  void appendExplanation(const std::string& text) {
    if (!grammarExplanation_.empty()) grammarExplanation_ += " ";
    grammarExplanation_ += text;
  }

  const PlanNode& plan_;
  const SimulationConfig& cfg_;
  Language lang_;
  Rng rng_;
  RuleLibrary library_;
  LanguageNode node_;
  std::vector<ActiveRule> active_;
  std::vector<SoundChangeRule> retiredRules_;  // all rules, by local index
  std::vector<EvolutionEvent> events_;         // local ids
  std::vector<PhonemeId> prevInventory_;
  std::vector<std::uint32_t> phonemeCount_;  // usage count per packed id
  bool inventoryDirty_ = false;
  std::vector<double> replacementCum_;  // cumulative rarity^2 weights
  std::vector<EventId> recentEndingChangeEvents_;  // local ids
  std::vector<EventId> caseLossEventsLocal_;       // local ids
  bool grammarDirty_ = false;
  std::string grammarExplanation_;
};

// Simulates the subtree rooted at `id`, in parallel when allowed.
void simulateSubtree(const std::vector<PlanNode>& plan, LanguageId id,
                     const Language& start, const SimulationConfig& cfg,
                     std::vector<BranchOutput>& outputs, bool parallel) {
  BranchSimulator sim(plan[id], start, cfg);
  BranchOutput out = sim.run();
  const Language final = out.node.finalState;
  outputs[id] = std::move(out);

  const std::vector<LanguageId>& children = plan[id].children;
  if (children.empty()) return;

  if (parallel) {
    std::vector<std::future<void>> futures;
    futures.reserve(children.size());
    for (LanguageId child : children) {
      futures.push_back(std::async(std::launch::async, [&, child] {
        simulateSubtree(plan, child, final, cfg, outputs, parallel);
      }));
    }
    for (auto& f : futures) f.get();
  } else {
    for (LanguageId child : children) {
      simulateSubtree(plan, child, final, cfg, outputs, parallel);
    }
  }
}

}  // namespace

std::vector<PhonemeId> Language::activeInventory() const {
  std::set<PhonemeId> ids;
  for (const LexicalEntry& e : lexicon.entries())
    ids.insert(e.form.begin(), e.form.end());
  for (const Paradigm& p : grammar.caseSystem.paradigms) {
    for (GCase c : grammar.caseSystem.cases) {
      const PhonemicForm& ending = p.endings[static_cast<std::size_t>(c)];
      ids.insert(ending.begin(), ending.end());
    }
  }
  return {ids.begin(), ids.end()};
}

SimulationResult EvolutionEngine::simulate(const Language& source,
                                           const SimulationConfig& config) {
  SimulationResult result;
  result.config = config;
  result.source = source;

  std::vector<PlanNode> plan = planTree(config, source.name);
  std::vector<BranchOutput> outputs(plan.size());

  unsigned hw = std::thread::hardware_concurrency();
  bool parallel = (config.threads == 0 ? hw > 1 : config.threads > 1);
  simulateSubtree(plan, 0, source, config, outputs, parallel);

  // Merge branch-local rules and events into global tables. Offsets are
  // assigned in language-id order, which is fixed by the tree plan, so the
  // merged result is identical regardless of execution interleaving.
  std::vector<std::uint32_t> ruleOffset(plan.size(), 0);
  std::vector<std::uint32_t> eventOffset(plan.size(), 0);
  std::uint32_t nextRule = 0, nextEvent = 0;
  for (std::size_t i = 0; i < outputs.size(); ++i) {
    ruleOffset[i] = nextRule;
    eventOffset[i] = nextEvent;
    nextRule += static_cast<std::uint32_t>(outputs[i].rules.size());
    nextEvent += static_cast<std::uint32_t>(outputs[i].events.size());
  }

  result.rules.reserve(nextRule);
  result.events.reserve(nextEvent);
  result.nodes.reserve(outputs.size());

  for (std::size_t i = 0; i < outputs.size(); ++i) {
    BranchOutput& out = outputs[i];
    for (SoundChangeRule& r : out.rules) {
      r.id += ruleOffset[i];
      result.rules.push_back(std::move(r));
    }
    for (EvolutionEvent& e : out.events) {
      e.id += eventOffset[i];
      if (e.rule != kNoRule) e.rule += ruleOffset[i];
      for (EventId& c : e.causes) c += eventOffset[i];
      result.events.push_back(std::move(e));
    }
    out.node.events.clear();  // refilled below from the merged log
    result.nodes.push_back(std::move(out.node));
  }

  // Fill node event lists from the merged log.
  for (const EvolutionEvent& e : result.events) {
    result.nodes[e.language].events.push_back(e.id);
  }

  // Remap rule references inside derivation timelines.
  for (std::size_t i = 0; i < result.nodes.size(); ++i) {
    for (DerivationTimeline& tl : result.nodes[i].wordTimelines) {
      for (DerivationStep& s : tl.steps) {
        if (s.rule != kNoRule) s.rule += ruleOffset[i];
      }
    }
  }

  return result;
}

}  // namespace lang
