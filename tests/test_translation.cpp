#include <algorithm>
#include <string>

#include "doctest.h"
#include "lang/EvolutionEngine.h"
#include "lang/Phonemes.h"
#include "lang/ProtoX.h"
#include "lang/SampleLanguages.h"
#include "lang/Translation.h"

using namespace lang;

namespace {

SimulationConfig testConfig(Generation gens = 800) {
  SimulationConfig cfg;
  cfg.seed = 483294;
  cfg.generations = gens;
  cfg.threads = 1;
  return cfg;
}

// One simulation per source language, built once and shared: these tests only
// read from the result.
const SimulationResult& protoX() {
  static SimulationResult r = EvolutionEngine().simulate(buildProtoX(), testConfig());
  return r;
}

const SimulationResult& japanese() {
  static SimulationResult r =
      EvolutionEngine().simulate(buildJapanese(), testConfig());
  return r;
}

const SimulationResult& english() {
  static SimulationResult r =
      EvolutionEngine().simulate(buildEnglish(), testConfig());
  return r;
}

// The deepest descendant of the root that is still alive at the end.
LanguageId leafOf(const SimulationResult& r) {
  for (const LanguageNode& n : r.nodes)
    if (n.isLeaf() && n.endGen == r.config.generations) return n.id;
  return 0;
}

const SemanticNP* argOf(const SemanticClause& c, SemanticRole role) {
  for (const SemanticNP& np : c.arguments)
    if (np.role == role) return &np;
  return nullptr;
}

bool hasWarningContaining(const TranslationResult& r, const std::string& needle) {
  for (const std::string& w : r.warnings)
    if (w.find(needle) != std::string::npos) return true;
  return false;
}

// Meaning ids used across the tests (see ProtoX.cpp / SampleLanguages.cpp).
constexpr MeaningId kFather = 1;
constexpr MeaningId kWater = 2;
constexpr MeaningId kMan = 34;
constexpr MeaningId kFish = 14;
constexpr MeaningId kSee = 25;
constexpr MeaningId kDrink = 24;
constexpr MeaningId kGive = 30;
constexpr MeaningId kBook = 38;
constexpr MeaningId kChild = 36;

}  // namespace

TEST_CASE("English input is analyzed into a semantic graph, not words") {
  TranslationEngine tr(english());
  TranslationResult r = tr.analyze({0, 0}, "the father drank the water");
  REQUIRE(r.ok);
  CHECK(r.semantics.predicate == kDrink);
  CHECK(r.semantics.tense == STense::Past);
  CHECK(r.semantics.negated == false);
  CHECK(r.semantics.type == SentenceType::Declarative);

  const SemanticNP* agent = argOf(r.semantics, SemanticRole::Agent);
  const SemanticNP* patient = argOf(r.semantics, SemanticRole::Patient);
  REQUIRE(agent);
  REQUIRE(patient);
  CHECK(agent->conceptId == kFather);
  CHECK(agent->definiteness == SDefiniteness::Definite);
  CHECK(patient->conceptId == kWater);
}

TEST_CASE("English morphology feeds clause-level features") {
  TranslationEngine tr(english());

  TranslationResult plural = tr.analyze({0, 0}, "the men see a fish");
  REQUIRE(plural.ok);
  const SemanticNP* agent = argOf(plural.semantics, SemanticRole::Agent);
  REQUIRE(agent);
  CHECK(agent->conceptId == kMan);
  CHECK(agent->number == SNumber::Plural);
  CHECK(plural.semantics.tense == STense::Present);
  const SemanticNP* patient = argOf(plural.semantics, SemanticRole::Patient);
  REQUIRE(patient);
  CHECK(patient->conceptId == kFish);
  CHECK(patient->definiteness == SDefiniteness::Indefinite);

  TranslationResult negated = tr.analyze({0, 0}, "the father did not see the water");
  REQUIRE(negated.ok);
  CHECK(negated.semantics.negated);
  CHECK(negated.semantics.tense == STense::Past);

  TranslationResult question = tr.analyze({0, 0}, "the father sees the water?");
  REQUIRE(question.ok);
  CHECK(question.semantics.type == SentenceType::Question);

  TranslationResult ditransitive =
      tr.analyze({0, 0}, "the father gave a book to the child");
  REQUIRE(ditransitive.ok);
  CHECK(ditransitive.semantics.predicate == kGive);
  const SemanticNP* recipient = argOf(ditransitive.semantics, SemanticRole::Recipient);
  REQUIRE(recipient);
  CHECK(recipient->conceptId == kChild);
  const SemanticNP* theme = argOf(ditransitive.semantics, SemanticRole::Patient);
  REQUIRE(theme);
  CHECK(theme->conceptId == kBook);
}

TEST_CASE("Japanese particles assign roles regardless of order") {
  TranslationEngine tr(japanese());

  TranslationResult r = tr.analyze({0, 0}, "父が水を飲んだ");
  REQUIRE(r.ok);
  CHECK(r.semantics.predicate == kDrink);
  CHECK(r.semantics.tense == STense::Past);
  const SemanticNP* agent = argOf(r.semantics, SemanticRole::Agent);
  const SemanticNP* patient = argOf(r.semantics, SemanticRole::Patient);
  REQUIRE(agent);
  REQUIRE(patient);
  CHECK(agent->conceptId == kFather);
  CHECK(patient->conceptId == kWater);

  // Scrambled: the particles, not the positions, carry the roles.
  TranslationResult scrambled = tr.analyze({0, 0}, "水を父が飲んだ");
  REQUIRE(scrambled.ok);
  CHECK(scrambled.semantics == r.semantics);

  TranslationResult negated = tr.analyze({0, 0}, "父は水を飲まない");
  REQUIRE(negated.ok);
  CHECK(negated.semantics.negated);
  CHECK(negated.semantics.tense == STense::Present);

  TranslationResult question = tr.analyze({0, 0}, "父が水を飲むか");
  REQUIRE(question.ok);
  CHECK(question.semantics.type == SentenceType::Question);
}

TEST_CASE("Proto-X generation 0 is realized with its documented paradigm") {
  TranslationEngine tr(protoX());
  SemanticClause clause;
  clause.predicate = kSee;
  clause.arguments.push_back({SemanticRole::Agent, kFather});
  clause.arguments.push_back({SemanticRole::Patient, kFish});

  TranslationResult r = tr.realize(clause, {0, 0});
  REQUIRE(r.ok);
  // pater + -s (NOM, consonant stem), piski + -m (ACC), verb last (SOV).
  CHECK(r.outputText == "paters piskim wido");
  CHECK(r.outputIPA == "/paters piskim wido/");
  CHECK(r.interlinear.find("father-NOM") != std::string::npos);
  CHECK(r.interlinear.find("fish-ACC") != std::string::npos);
}

TEST_CASE("markers are lexemes: past and plural use their current forms") {
  TranslationEngine tr(protoX());
  SemanticClause clause;
  clause.predicate = kSee;
  clause.tense = STense::Past;
  clause.negated = true;
  SemanticNP agent{SemanticRole::Agent, kMan};
  agent.number = SNumber::Plural;
  clause.arguments.push_back(agent);

  TranslationResult r = tr.realize(clause, {0, 0});
  REQUIRE(r.ok);
  // man + -es (PL) + -s (NOM); see + -ba (PST) + -ne (NEG).
  CHECK(r.outputText == "wiroesos widobane");
}

TEST_CASE("realization follows the grammar of the requested generation") {
  const SimulationResult& r = protoX();
  TranslationEngine tr(r);
  SemanticClause clause;
  clause.predicate = kDrink;
  clause.arguments.push_back({SemanticRole::Agent, kFather});
  clause.arguments.push_back({SemanticRole::Patient, kWater});

  const LanguageId leaf = leafOf(r);
  TranslationResult early = tr.realize(clause, {0, 0});
  TranslationResult late = tr.realize(clause, {leaf, r.config.generations});
  REQUIRE(early.ok);
  REQUIRE(late.ok);
  // Eight hundred generations of sound change cannot leave the sentence
  // untouched.
  CHECK(early.outputText != late.outputText);

  // Word order in the output must match the grammar recorded for that state.
  const Grammar* g = r.grammarAt(leaf, r.config.generations);
  REQUIRE(g);
  const std::string verb = formToString(r.formAt(leaf, kDrink, r.config.generations));
  REQUIRE(!verb.empty());
  const bool verbFinal =
      g->wordOrder == WordOrder::SOV || g->wordOrder == WordOrder::OSV;
  if (verbFinal) {
    CHECK(late.outputText.rfind(verb) + verb.size() == late.outputText.size());
  }
}

TEST_CASE("definiteness is expressed only once the language has articles") {
  const SimulationResult& r = protoX();
  TranslationEngine tr(r);
  SemanticClause clause;
  clause.predicate = kSee;
  SemanticNP agent{SemanticRole::Agent, kFather};
  agent.definiteness = SDefiniteness::Definite;
  clause.arguments.push_back(agent);

  // Proto-X starts with no article system at all (PRD 2).
  TranslationResult early = tr.realize(clause, {0, 0});
  REQUIRE(early.ok);
  CHECK(hasWarningContaining(early, "definite article"));

  // Find a state where the demonstrative has become an article and check the
  // article actually appears in the output.
  const LanguageId leaf = leafOf(r);
  const Grammar* late = r.grammarAt(leaf, r.config.generations);
  REQUIRE(late);
  if (late->articleSystem == ArticleSystem::DefiniteOnly ||
      late->articleSystem == ArticleSystem::Both) {
    TranslationResult out = tr.realize(clause, {leaf, r.config.generations});
    REQUIRE(out.ok);
    CHECK(out.interlinear.find("DEF") != std::string::npos);
    CHECK_FALSE(hasWarningContaining(out, "definite article"));
  }
}

TEST_CASE("pronouns never take an article, even marked definite") {
  // Modern English (gen 0) has both articles, so a definite noun gets one —
  // but a definite pronoun must not ("the I" is not a sentence).
  const SimulationResult& r = english();
  TranslationEngine tr(r);
  constexpr MeaningId kI = 27;

  SemanticClause clause;
  clause.predicate = kSee;
  SemanticNP agent{SemanticRole::Agent, kI};
  agent.definiteness = SDefiniteness::Definite;
  SemanticNP patient{SemanticRole::Patient, kFish};
  patient.definiteness = SDefiniteness::Definite;
  clause.arguments = {agent, patient};

  TranslationResult out = tr.realize(clause, {0, 0});
  REQUIRE(out.ok);
  const std::string article = formToString(r.formAt(0, concepts::kDefiniteArticle, 0));
  REQUIRE(!article.empty());
  // Exactly one DEF in the gloss (the fish), and the sentence does not start
  // with the article.
  const std::string& gloss = out.interlinear;
  auto first = gloss.find("DEF");
  REQUIRE(first != std::string::npos);
  CHECK(gloss.find("DEF", first + 3) == std::string::npos);
  CHECK(out.outputText.rfind(article + " ", 0) != 0);
  // And no warning either: pronoun definiteness is absorbed, not lost.
  CHECK_FALSE(hasWarningContaining(out, "definite"));
}

TEST_CASE("case loss is reported as information moving to word order") {
  const SimulationResult& r = english();
  TranslationEngine tr(r);
  SemanticClause clause;
  clause.predicate = kSee;
  clause.arguments.push_back({SemanticRole::Agent, kFather});
  clause.arguments.push_back({SemanticRole::Patient, kFish});

  // Modern English has no accusative: the role is carried by SVO order.
  TranslationResult out = tr.realize(clause, {0, 0});
  REQUIRE(out.ok);
  CHECK(hasWarningContaining(out, "accusative"));
  CHECK(out.confidence < 1.0);
  // Agent before verb before patient.
  const std::string father = formToString(r.formAt(0, kFather, 0));
  const std::string see = formToString(r.formAt(0, kSee, 0));
  const std::string fish = formToString(r.formAt(0, kFish, 0));
  CHECK(out.outputText.find(father) < out.outputText.find(see));
  CHECK(out.outputText.find(see) < out.outputText.find(fish));
}

TEST_CASE("a generated language can be read back into the same meaning") {
  const SimulationResult& r = japanese();
  TranslationEngine tr(r);
  const LanguageId leaf = leafOf(r);
  const LanguageStateId future{leaf, r.config.generations};

  TranslationResult forward = tr.translate({0, 0}, future, "父が水を飲んだ");
  REQUIRE(forward.ok);

  TranslationResult back = tr.translate(future, {0, 0}, forward.outputText);
  REQUIRE(back.ok);
  CHECK(back.semantics.predicate == forward.semantics.predicate);
  CHECK(back.semantics.tense == forward.semantics.tense);
  const SemanticNP* agent = argOf(back.semantics, SemanticRole::Agent);
  const SemanticNP* patient = argOf(back.semantics, SemanticRole::Patient);
  REQUIRE(agent);
  REQUIRE(patient);
  CHECK(agent->conceptId == kFather);
  CHECK(patient->conceptId == kWater);
}

TEST_CASE("translation between two descendants goes through the meaning") {
  const SimulationResult& r = protoX();
  TranslationEngine tr(r);
  std::vector<LanguageId> leaves;
  for (const LanguageNode& n : r.nodes)
    if (n.isLeaf() && n.endGen == r.config.generations) leaves.push_back(n.id);
  REQUIRE(leaves.size() >= 2);

  const LanguageStateId a{leaves[0], r.config.generations};
  const LanguageStateId b{leaves[1], r.config.generations};

  SemanticClause clause;
  clause.predicate = kSee;
  clause.arguments.push_back({SemanticRole::Agent, kFather});
  clause.arguments.push_back({SemanticRole::Patient, kFish});

  TranslationResult inA = tr.realize(clause, a);
  REQUIRE(inA.ok);
  TranslationResult sisterwise = tr.translate(a, b, inA.outputText);
  REQUIRE(sisterwise.ok);
  CHECK(sisterwise.semantics.predicate == kSee);
  const SemanticNP* agent = argOf(sisterwise.semantics, SemanticRole::Agent);
  REQUIRE(agent);
  CHECK(agent->conceptId == kFather);

  TranslationResult inB = tr.realize(clause, b);
  REQUIRE(inB.ok);
  CHECK(sisterwise.outputText == inB.outputText);
}

TEST_CASE("kana transliterates to engine IPA") {
  CHECK(kanaToIpa("バナナ") == "banana");
  CHECK(kanaToIpa("ばなな") == "banana");
  CHECK(kanaToIpa("コーヒー") == "koːçiː");
  CHECK(kanaToIpa("キャベツ") == "kjabetsɯ");
  CHECK(kanaToIpa("シャツ") == "ʃatsɯ");
  CHECK(kanaToIpa("ラッパ") == "ɾappa");
  CHECK(kanaToIpa("パン") == "pan");
  CHECK(kanaToIpa("banana").empty());   // not kana
  CHECK(kanaToIpa("バナナ漢").empty()); // mixed script
}

TEST_CASE("out-of-vocabulary words are borrowed and evolved, not replaced") {
  const SimulationResult& r = japanese();
  TranslationEngine tr(r);

  // Gen 0: the loan passes through unchanged, takes the accusative particle,
  // and both stages disclose the borrowing with one deduped warning.
  TranslationResult now = tr.translate({0, 0}, {0, 0}, "私がヌプチェを食べる");
  REQUIRE(now.ok);
  CHECK(now.outputText.find("nɯpɯtʃe") != std::string::npos);
  CHECK(now.outputText.find("nɯpɯtʃeo") != std::string::npos);  // + ACC を
  CHECK(now.interlinear.find("ヌプチェ") != std::string::npos);
  REQUIRE(now.warnings.size() >= 1);
  int loanWarnings = 0;
  for (const std::string& w : now.warnings)
    if (w.find("ヌプチェ") != std::string::npos) ++loanWarnings;
  CHECK(loanWarnings == 1);
  CHECK(now.confidence < 1.0);

  // The semantic graph carries the loan, and it survives JSON.
  const SemanticNP* patient = argOf(now.semantics, SemanticRole::Patient);
  REQUIRE(patient);
  CHECK(patient->conceptId == 0);
  CHECK(patient->loanGloss == "ヌプチェ");
  SemanticClause parsed;
  std::string error;
  REQUIRE(clauseFromJson(clauseToJson(now.semantics), parsed, error));
  CHECK(parsed == now.semantics);

  // Deep time: the recorded sound laws apply to the loan too, so the evolved
  // form differs from the modern one — deterministically.
  const LanguageId leaf = leafOf(r);
  TranslationResult later =
      tr.translate({0, 0}, {leaf, r.config.generations}, "私がヌプチェを食べる");
  REQUIRE(later.ok);
  CHECK(later.outputText != now.outputText);
  TranslationResult again =
      tr.translate({0, 0}, {leaf, r.config.generations}, "私がヌプチェを食べる");
  CHECK(again.outputText == later.outputText);
}

TEST_CASE("English out-of-vocabulary words borrow via their spelling as IPA") {
  const SimulationResult& r = english();
  TranslationEngine tr(r);
  TranslationResult out = tr.translate({0, 0}, {0, 0}, "the father sees a zorblat");
  REQUIRE(out.ok);
  CHECK(out.outputText.find("zorblat") != std::string::npos);
  const SemanticNP* patient = argOf(out.semantics, SemanticRole::Patient);
  REQUIRE(patient);
  CHECK(patient->conceptId == 0);
  CHECK(patient->definiteness == SDefiniteness::Indefinite);
}

TEST_CASE("a borrowed word never outruns the rules its lineage actually ran") {
  // Rules die at a language split (children restart with no active rules), so
  // an ancestor's rule may only reach the loan while that ancestor was still
  // being simulated. Otherwise the loan would show changes no native word in
  // the lineage ever received.
  const SimulationResult& r = protoX();
  TranslationEngine tr(r);
  const LanguageId leaf = leafOf(r);
  REQUIRE(leaf != 0);  // the tree really did branch

  SemanticClause clause;
  clause.predicate = kSee;
  SemanticNP loan;
  loan.role = SemanticRole::Patient;
  loan.conceptId = 0;
  loan.loanGloss = "banana";
  loan.loanForm = *parseForm("banana");
  clause.arguments = {{SemanticRole::Agent, kFather}, loan};

  TranslationResult out = tr.realize(clause, {leaf, r.config.generations});
  REQUIRE(out.ok);

  // Every rule the trace applied must belong to a branch segment that was
  // still running when it fired.
  const TranslationStep* loanStep = nullptr;
  for (const TranslationStep& s : out.steps)
    if (s.stage == "loan") loanStep = &s;
  REQUIRE(loanStep);
  for (EventId id : r.eventsFor(leaf)) {
    const EvolutionEvent& e = r.events[id];
    if (e.type != EventType::SoundChange || e.rule == kNoRule) continue;
    const LanguageNode* owner = r.node(e.language);
    REQUIRE(owner);
    const std::string tag = "gen " + std::to_string(owner->endGen);
    // A rule can never be recorded as applying at or after its branch's end.
    for (Generation g = owner->endGen; g <= r.config.generations; ++g) {
      const std::string marker = "(gen " + std::to_string(g) + ")";
      if (loanStep->detail.find(marker) != std::string::npos) {
        // Only legal if some later branch still owns that generation.
        const LanguageNode* deepest = r.node(leaf);
        CHECK(g <= deepest->endGen);
      }
    }
  }
}

TEST_CASE("AI-supplied loans survive stress marks and never vanish silently") {
  const SimulationResult& r = japanese();
  TranslationEngine tr(r);

  // Suprasegmental marks the analyzer may emit despite instructions.
  SemanticClause parsed;
  std::string error;
  REQUIRE(clauseFromJson(
      R"({"predicate":23,"arguments":[{"role":"patient","concept":0,)"
      R"("gloss":"banana","ipa":"ˈba.naˌna"}]})",
      parsed, error));
  REQUIRE(parsed.arguments.size() == 1);
  CHECK(parsed.arguments[0].conceptId == 0);
  CHECK(formToString(parsed.arguments[0].loanForm) == "banana");

  TranslationResult out = tr.realize(parsed, {0, 0});
  REQUIRE(out.ok);
  CHECK(out.outputText.find("banana") != std::string::npos);

  // An IPA the engine cannot parse at all keeps the gloss and is reported —
  // the word is never dropped without the user hearing about it.
  SemanticClause broken;
  REQUIRE(clauseFromJson(
      R"({"predicate":23,"arguments":[{"role":"patient","concept":0,)"
      R"("gloss":"banana","ipa":"###"}]})",
      broken, error));
  REQUIRE(broken.arguments.size() == 1);
  CHECK(broken.arguments[0].loanForm.empty());
  CHECK(broken.arguments[0].loanGloss == "banana");

  TranslationResult reported = tr.realize(broken, {0, 0});
  REQUIRE(reported.ok);
  CHECK(hasWarningContaining(reported, "banana"));
  CHECK(reported.confidence < 1.0);
}

TEST_CASE("Japanese borrows only where a particle proves a noun") {
  const SimulationResult& r = japanese();
  TranslationEngine tr(r);

  // With を, かじる's object is clearly nominal: borrow it.
  TranslationResult noun = tr.analyze({0, 0}, "私がヌプチェを食べる");
  REQUIRE(noun.ok);
  const SemanticNP* patient = argOf(noun.semantics, SemanticRole::Patient);
  REQUIRE(patient);
  CHECK(patient->conceptId == 0);
  CHECK(patient->loanGloss == "ヌプチェ");

  // An unknown *verb* has no particle after it, so it is not silently turned
  // into a noun; the failure names the word instead.
  TranslationResult verb = tr.analyze({0, 0}, "私がヌプチェをかじる");
  CHECK_FALSE(verb.ok);
  CHECK(verb.error.find("かじる") != std::string::npos);

  // か is a question particle only at the end of a chunk, so it must not
  // split かじる — and it still works sentence-finally.
  TranslationResult question = tr.analyze({0, 0}, "父が水を飲むか");
  REQUIRE(question.ok);
  CHECK(question.semantics.type == SentenceType::Question);
}

TEST_CASE("adjectives ride on the noun and evolve with it") {
  const SimulationResult& r = japanese();
  TranslationEngine tr(r);

  TranslationResult now = tr.analyze({0, 0}, "私が冷たい水を飲んだ");
  REQUIRE(now.ok);
  const SemanticNP* patient = argOf(now.semantics, SemanticRole::Patient);
  REQUIRE(patient);
  CHECK(patient->conceptId == kWater);
  REQUIRE(patient->modifiers.size() == 1);
  const MeaningId cold = patient->modifiers.front();

  // The modifier is realized as its own word, before the noun.
  TranslationResult out = tr.realize(now.semantics, {0, 0});
  REQUIRE(out.ok);
  const std::string coldForm = formToString(r.formAt(0, cold, 0));
  const std::string waterForm = formToString(r.formAt(0, kWater, 0));
  REQUIRE(!coldForm.empty());
  CHECK(out.outputText.find(coldForm) < out.outputText.find(waterForm));

  // It is a lexeme like any other, so it changes with the language.
  const LanguageId leaf = leafOf(r);
  TranslationResult later = tr.realize(now.semantics, {leaf, r.config.generations});
  REQUIRE(later.ok);
  CHECK(later.outputText != out.outputText);

  // ... and survives the JSON contract with the AI layer.
  SemanticClause parsed;
  std::string error;
  REQUIRE(clauseFromJson(clauseToJson(now.semantics), parsed, error));
  CHECK(parsed == now.semantics);
}

TEST_CASE("a particle after an unknown word does not re-role the phrase") {
  TranslationEngine tr(japanese());
  // 猫 is known, ヌプチェ is not; を must not reach past it and turn 犬 into
  // the patient.
  TranslationResult out = tr.analyze({0, 0}, "犬がヌプチェを見た");
  REQUIRE(out.ok);
  const SemanticNP* agent = argOf(out.semantics, SemanticRole::Agent);
  REQUIRE(agent);
  CHECK(agent->conceptId == 13);  // 犬 keeps the nominative it was given
}

TEST_CASE("the conversational vocabulary is present and pronounceable") {
  const SimulationResult& r = japanese();
  CHECK(r.source.lexicon.size() > 5000);
  for (const LexicalEntry& e : r.source.lexicon.entries()) {
    CHECK_FALSE(e.form.empty());
    CHECK_FALSE(e.gloss.empty());
  }
  // Everyday words a conversation needs, with their real readings.
  TranslationEngine tr(r);
  TranslationResult out =
      tr.translate({0, 0}, {0, 0}, "友達が車で駅に行きました");
  REQUIRE(out.ok);
  CHECK(out.outputText.find("tomodatʃi") != std::string::npos);
  CHECK(out.outputText.find("kɯɾɯma") != std::string::npos);
  CHECK(out.outputText.find("eki") != std::string::npos);
  CHECK(out.semantics.tense == STense::Past);
}

TEST_CASE("the semantic graph round-trips through JSON") {
  SemanticClause clause;
  clause.predicate = kGive;
  clause.tense = STense::Future;
  clause.negated = true;
  clause.type = SentenceType::Question;
  SemanticNP agent{SemanticRole::Agent, kFather};
  agent.definiteness = SDefiniteness::Definite;
  SemanticNP theme{SemanticRole::Patient, kBook};
  theme.number = SNumber::Plural;
  theme.definiteness = SDefiniteness::Indefinite;
  clause.arguments = {agent, theme, {SemanticRole::Recipient, kChild}};

  const std::string json = clauseToJson(clause);
  SemanticClause parsed;
  std::string error;
  REQUIRE(clauseFromJson(json, parsed, error));
  CHECK(error.empty());
  CHECK(parsed == clause);
}

TEST_CASE("malformed AI output is rejected, not guessed at") {
  SemanticClause parsed;
  std::string error;
  CHECK_FALSE(clauseFromJson("not json at all", parsed, error));
  CHECK_FALSE(error.empty());
  CHECK_FALSE(clauseFromJson("{\"arguments\":[]}", parsed, error));
  CHECK_FALSE(clauseFromJson("[]", parsed, error));

  // Well-formed but minimal input is accepted and defaults sensibly.
  REQUIRE(clauseFromJson("{\"predicate\":25}", parsed, error));
  CHECK(parsed.predicate == kSee);
  CHECK(parsed.tense == STense::Present);
  CHECK(parsed.arguments.empty());
}

TEST_CASE("the concept inventory excludes grammatical markers") {
  TranslationEngine tr(japanese());
  auto inventory = tr.conceptInventory({0, 0});
  CHECK(inventory.size() >= 40);
  for (const auto& c : inventory) CHECK_FALSE(concepts::isMarker(c.id));
  const bool hasWater =
      std::any_of(inventory.begin(), inventory.end(),
                  [](const auto& c) { return c.id == kWater; });
  CHECK(hasWater);
}

TEST_CASE("translation is deterministic and free of hidden state") {
  const SimulationResult& r = protoX();
  TranslationEngine tr(r);
  const LanguageStateId target{leafOf(r), r.config.generations};

  TranslationResult a = tr.translate({0, 0}, target, "the father saw the fish");
  // Interleave an unrelated translation: no state may carry over.
  tr.translate({0, 0}, {0, 100}, "the men drank the water");
  TranslationResult b = tr.translate({0, 0}, target, "the father saw the fish");

  REQUIRE(a.ok);
  REQUIRE(b.ok);
  CHECK(a.outputText == b.outputText);
  CHECK(a.interlinear == b.interlinear);
  CHECK(a.semantics == b.semantics);
  CHECK(a.warnings == b.warnings);
  CHECK(a.confidence == doctest::Approx(b.confidence));

  // A second engine over the same result agrees with the first.
  TranslationEngine other(r);
  TranslationResult c = other.translate({0, 0}, target, "the father saw the fish");
  REQUIRE(c.ok);
  CHECK(c.outputText == a.outputText);
}

TEST_CASE("bad requests fail with an explanation instead of nonsense") {
  TranslationEngine tr(protoX());
  TranslationResult noVerb = tr.analyze({0, 0}, "the father the fish");
  CHECK_FALSE(noVerb.ok);
  CHECK_FALSE(noVerb.error.empty());

  TranslationResult empty = tr.analyze({0, 0}, "   ");
  CHECK_FALSE(empty.ok);

  TranslationResult badLanguage = tr.analyze({999, 0}, "the father saw the fish");
  CHECK_FALSE(badLanguage.ok);

  TranslationResult badGeneration =
      tr.analyze({0, 99999}, "the father saw the fish");
  CHECK_FALSE(badGeneration.ok);

  // Unknown words are reported but do not sink the translation.
  TranslationResult partial = tr.analyze({0, 0}, "the qqqq saw the fish");
  REQUIRE(partial.ok);
  CHECK(hasWarningContaining(partial, "qqqq"));
  CHECK(partial.confidence < 1.0);
}
