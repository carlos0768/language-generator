// langevolve — command-line front end for the language evolution engine.
//
// The engine is UI-independent (PRD 3); this tool exercises the full
// pipeline end to end: create a language, simulate, inspect histories,
// save/load projects, and verify determinism.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "lang/EvolutionEngine.h"
#include "lang/GrammarCoupling.h"
#include "lang/Phonemes.h"
#include "lang/ProtoX.h"
#include "lang/SampleLanguages.h"
#include "lang/Serialization.h"
#include "lang/Translation.h"

using namespace lang;

namespace {

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

std::optional<std::string> readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

bool writeFile(const std::string& path, const std::string& content) {
  std::ofstream out(path, std::ios::binary);
  if (!out) return false;
  out << content;
  return out.good();
}

struct Args {
  std::vector<std::string> positional;
  std::map<std::string, std::string> options;  // --key value / --flag ""

  bool has(const std::string& key) const { return options.count(key) > 0; }
  std::string get(const std::string& key, const std::string& def = "") const {
    auto it = options.find(key);
    return it == options.end() ? def : it->second;
  }
};

Args parseArgs(int argc, char** argv, int startAt) {
  Args args;
  for (int i = startAt; i < argc; ++i) {
    std::string a = argv[i];
    if (a.rfind("--", 0) == 0) {
      std::string key = a.substr(2);
      if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) {
        args.options[key] = argv[++i];
      } else {
        args.options[key] = "";
      }
    } else {
      args.positional.push_back(a);
    }
  }
  return args;
}

SimulationConfig configFromArgs(const Args& args) {
  SimulationConfig cfg;
  cfg.seed = std::stoull(args.get("seed", "483294"));
  cfg.generations =
      static_cast<Generation>(std::stoul(args.get("generations", "800")));
  cfg.soundChangeRate = std::stod(args.get("sound-rate", "1.0"));
  cfg.grammarChangeRate = std::stod(args.get("grammar-rate", "1.0"));
  cfg.lexicalReplacementRate = std::stod(args.get("lex-rate", "1.0"));
  cfg.enableBranching = args.get("branching", "1") != "0";
  cfg.branchingRate = std::stod(args.get("branching-rate", "0.004"));
  cfg.maxLanguages =
      static_cast<std::uint32_t>(std::stoul(args.get("max-languages", "3")));
  if (args.has("threads"))
    cfg.threads = static_cast<std::uint32_t>(std::stoul(args.get("threads")));
  if (args.get("desc-lang") == "ja") cfg.descLanguage = DescLang::Japanese;
  return cfg;
}

// Selects one of the bundled source languages (PRD sample data).
std::optional<Language> builtinSource(const std::string& name) {
  if (name.empty() || name == "proto-x") return buildProtoX();
  if (name == "japanese" || name == "ja") return buildJapanese();
  if (name == "english" || name == "en") return buildEnglish();
  return std::nullopt;
}

std::optional<MeaningId> meaningByGloss(const SimulationResult& result,
                                        const std::string& gloss) {
  for (const LexicalEntry& e : result.source.lexicon.entries()) {
    if (e.gloss == gloss) return e.meaning;
  }
  return std::nullopt;
}

LanguageId pickLanguage(const SimulationResult& result, const Args& args) {
  if (args.has("lang"))
    return static_cast<LanguageId>(std::stoul(args.get("lang")));
  // Default: the first leaf (deepest continuation of the root lineage).
  for (const LanguageNode& n : result.nodes) {
    if (n.isLeaf()) return n.id;
  }
  return 0;
}

// ---------------------------------------------------------------------------
// Pretty printers
// ---------------------------------------------------------------------------

void printTree(const SimulationResult& result, LanguageId id = 0,
               std::string prefix = "", bool last = true) {
  const LanguageNode* n = result.node(id);
  if (!n) return;
  if (prefix.empty()) {
    std::printf("%s  [id %u, gen %u-%u]\n", n->name.c_str(), n->id, n->birthGen,
                n->endGen);
  } else {
    std::printf("%s%s %s  [id %u, gen %u-%u]\n", prefix.c_str(),
                last ? "└──" : "├──", n->name.c_str(), n->id, n->birthGen,
                n->endGen);
  }
  std::string childPrefix =
      prefix.empty() ? "" : prefix + (last ? "    " : "│   ");
  if (prefix.empty()) childPrefix = "";
  for (std::size_t i = 0; i < n->children.size(); ++i) {
    printTree(result, n->children[i], childPrefix.empty() ? " " : childPrefix,
              i + 1 == n->children.size());
  }
}

void printDerivation(const SimulationResult& result, LanguageId lang,
                     MeaningId meaning) {
  const LexicalEntry* src = result.source.lexicon.find(meaning);
  std::printf("=== %s ===\n", src ? src->gloss.c_str() : "?");
  std::vector<DerivationStep> chain = result.derivationChain(lang, meaning);
  for (std::size_t i = 0; i < chain.size(); ++i) {
    const DerivationStep& s = chain[i];
    if (i > 0) {
      std::string why = s.rule != kNoRule ? result.rules[s.rule].description
                                          : s.note;
      std::printf("    | %s\n", why.c_str());
    }
    std::printf("  gen %-5u %s\n", s.gen, formToString(s.result).c_str());
  }
}

void printGrammar(const Grammar& g) {
  std::printf("  word order : %s\n", wordOrderName(g.wordOrder));
  std::printf("  cases      : %zu", g.caseSystem.cases.size());
  if (!g.caseSystem.cases.empty()) {
    std::printf(" (");
    for (std::size_t i = 0; i < g.caseSystem.cases.size(); ++i) {
      if (i) std::printf(", ");
      std::printf("%s", caseName(g.caseSystem.cases[i]));
    }
    std::printf(")");
  }
  std::printf("\n");
  std::printf("  articles   : %s\n", articleSystemName(g.articleSystem));
  std::printf("  tense      : %s\n", tenseSystemName(g.tenseSystem));
  std::printf("  genders    : %u\n", g.grammaticalGenders);
}

void printGrammarTimeline(const SimulationResult& result, LanguageId lang) {
  // Collect snapshots along the root->lang path.
  std::vector<const LanguageNode*> path;
  for (const LanguageNode* cur = result.node(lang); cur;
       cur = cur->parent ? result.node(*cur->parent) : nullptr) {
    path.push_back(cur);
  }
  for (auto it = path.rbegin(); it != path.rend(); ++it) {
    for (const GrammarSnapshot& s : (*it)->grammarSnapshots) {
      std::printf("--- generation %u (%s) ---\n", s.gen, (*it)->name.c_str());
      printGrammar(s.grammar);
      if (!s.explanation.empty()) std::printf("  why: %s\n", s.explanation.c_str());
    }
  }
}

void printInventory(const SimulationResult& result, LanguageId lang,
                    Generation gen) {
  std::vector<PhonemeId> inv = result.inventoryAt(lang, gen);
  std::string consonants, vowels;
  for (PhonemeId id : inv) {
    std::string sym = "/" + ipaSymbol(id) + "/ ";
    (isVowel(id) ? vowels : consonants) += sym;
  }
  std::printf("Phoneme inventory of language %u at generation %u:\n", lang,
              gen);
  std::printf("  consonants: %s\n", consonants.c_str());
  std::printf("  vowels    : %s\n", vowels.c_str());

  // Diff against the previous recorded state (PRD 24 +/- highlighting).
  const LanguageNode* n = result.node(lang);
  if (n) {
    const InventoryDelta* lastDelta = nullptr;
    for (const InventoryDelta& d : n->inventoryDeltas) {
      if (d.gen <= gen) lastDelta = &d;
    }
    if (lastDelta && (!lastDelta->added.empty() || !lastDelta->removed.empty())) {
      std::printf("  changes at gen %u: ", lastDelta->gen);
      for (PhonemeId id : lastDelta->added)
        std::printf("+/%s/ ", ipaSymbol(id).c_str());
      for (PhonemeId id : lastDelta->removed)
        std::printf("-/%s/ ", ipaSymbol(id).c_str());
      std::printf("\n");
    }
  }
}

void printVocabularyTable(const SimulationResult& result, LanguageId lang,
                          Generation from, Generation to) {
  std::printf("%-12s %-14s %-14s\n", "meaning", ("gen " + std::to_string(from)).c_str(),
              ("gen " + std::to_string(to)).c_str());
  for (const LexicalEntry& e : result.source.lexicon.entries()) {
    PhonemicForm a = result.formAt(lang, e.meaning, from);
    PhonemicForm b = result.formAt(lang, e.meaning, to);
    std::printf("%-12s %-14s %-14s\n", e.gloss.c_str(),
                formToString(a).c_str(), formToString(b).c_str());
  }
}

void printTimeline(const SimulationResult& result, LanguageId lang,
                   const std::string& typeFilter) {
  std::vector<EventId> ids = result.eventsFor(lang);
  for (EventId id : ids) {
    const EvolutionEvent& e = result.events[id];
    std::string type = eventTypeName(e.type);
    if (!typeFilter.empty() && type != typeFilter) continue;
    std::printf("gen %-5u [%s] (lang %u) %s\n", e.generation, type.c_str(),
                e.language, e.description.c_str());
    for (EventId c : e.causes) {
      std::printf("            caused by: gen %u %s\n",
                  result.events[c].generation,
                  result.events[c].description.c_str());
    }
  }
}

// ---------------------------------------------------------------------------
// Subcommands
// ---------------------------------------------------------------------------

int cmdDemo(const Args& args) {
  auto maybeSource = builtinSource(args.get("builtin"));
  if (!maybeSource) {
    std::fprintf(stderr, "error: unknown builtin '%s' (proto-x|japanese|english)\n",
                 args.get("builtin").c_str());
    return 1;
  }
  Language source = *maybeSource;
  SimulationConfig cfg = configFromArgs(args);

  std::printf("Language Evolution Simulator — demo\n");
  std::printf("source: %s | seed %llu | %u generations | branching %s\n\n",
              source.name.c_str(),
              static_cast<unsigned long long>(cfg.seed), cfg.generations,
              cfg.enableBranching ? "on" : "off");

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(source, cfg);

  std::printf("=== Family tree ===\n");
  printTree(result);
  std::printf("\n");

  LanguageId leaf = pickLanguage(result, args);
  const LanguageNode* leafNode = result.node(leaf);
  std::printf("=== Vocabulary evolution (%s) ===\n",
              leafNode->name.c_str());
  printVocabularyTable(result, leaf, 0, cfg.generations);
  std::printf("\n");

  // Meaning ids 1, 4, 2 = father/hundred/water across all builtin sources.
  for (MeaningId m : {MeaningId{1}, MeaningId{4}, MeaningId{2}}) {
    if (result.source.lexicon.find(m)) {
      printDerivation(result, leaf, m);
      std::printf("\n");
    }
  }

  std::printf("=== Grammar evolution (%s) ===\n", leafNode->name.c_str());
  printGrammarTimeline(result, leaf);
  std::printf("\n");

  printInventory(result, leaf, cfg.generations);
  std::printf("\n");

  // Event summary.
  std::map<std::string, int> counts;
  for (const EvolutionEvent& e : result.events) counts[eventTypeName(e.type)]++;
  std::printf("=== Events ===\n");
  for (const auto& [type, count] : counts)
    std::printf("  %-20s %d\n", type.c_str(), count);

  return 0;
}

int cmdSimulate(const Args& args) {
  Language source;
  if (args.has("source")) {
    auto text = readFile(args.get("source"));
    if (!text) {
      std::fprintf(stderr, "error: cannot read %s\n",
                   args.get("source").c_str());
      return 1;
    }
    auto lang = languageFromJson(*text);
    if (!lang) {
      std::fprintf(stderr, "error: invalid language JSON\n");
      return 1;
    }
    source = *lang;
  } else {
    auto maybeSource = builtinSource(args.get("builtin"));
    if (!maybeSource) {
      std::fprintf(stderr,
                   "error: unknown builtin '%s' (proto-x|japanese|english)\n",
                   args.get("builtin").c_str());
      return 1;
    }
    source = *maybeSource;
  }

  SimulationConfig cfg = configFromArgs(args);
  EvolutionEngine engine;
  SimulationResult result = engine.simulate(source, cfg);

  std::string out = args.get("out", "project.json");
  if (!writeFile(out, projectToJson(result))) {
    std::fprintf(stderr, "error: cannot write %s\n", out.c_str());
    return 1;
  }
  std::printf("simulated %zu language(s), %zu rule(s), %zu event(s) -> %s\n",
              result.nodes.size(), result.rules.size(), result.events.size(),
              out.c_str());
  return 0;
}

std::optional<SimulationResult> loadProject(const Args& args) {
  if (args.positional.empty()) {
    std::fprintf(stderr, "error: project file required\n");
    return std::nullopt;
  }
  auto text = readFile(args.positional[0]);
  if (!text) {
    std::fprintf(stderr, "error: cannot read %s\n",
                 args.positional[0].c_str());
    return std::nullopt;
  }
  auto result = projectFromJson(*text);
  if (!result) {
    std::fprintf(stderr, "error: invalid project JSON\n");
    return std::nullopt;
  }
  return result;
}

int cmdInspect(const Args& args) {
  auto maybeResult = loadProject(args);
  if (!maybeResult) return 1;
  const SimulationResult& result = *maybeResult;
  LanguageId lang = pickLanguage(result, args);

  if (args.has("word")) {
    auto m = meaningByGloss(result, args.get("word"));
    if (!m) {
      std::fprintf(stderr, "error: unknown word '%s'\n",
                   args.get("word").c_str());
      return 1;
    }
    printDerivation(result, lang, *m);
    return 0;
  }
  if (args.has("grammar")) {
    printGrammarTimeline(result, lang);
    return 0;
  }
  if (args.has("phonemes")) {
    Generation gen = args.has("gen")
                         ? static_cast<Generation>(std::stoul(args.get("gen")))
                         : result.config.generations;
    printInventory(result, lang, gen);
    return 0;
  }
  if (args.has("tree")) {
    printTree(result);
    return 0;
  }
  if (args.has("timeline")) {
    printTimeline(result, lang, args.get("type"));
    return 0;
  }
  if (args.has("vocabulary")) {
    Generation from =
        args.has("from") ? static_cast<Generation>(std::stoul(args.get("from")))
                         : 0;
    Generation to = args.has("to")
                        ? static_cast<Generation>(std::stoul(args.get("to")))
                        : result.config.generations;
    printVocabularyTable(result, lang, from, to);
    return 0;
  }
  std::fprintf(stderr,
               "usage: langevolve inspect <project.json> "
               "(--word W | --grammar | --phonemes [--gen G] | --tree | "
               "--timeline [--type T] | --vocabulary [--from A --to B]) "
               "[--lang ID]\n");
  return 1;
}

int cmdVerify(const Args& args) {
  auto maybeResult = loadProject(args);
  if (!maybeResult) return 1;
  const SimulationResult& stored = *maybeResult;

  EvolutionEngine engine;
  SimulationResult rerun = engine.simulate(stored.source, stored.config);
  if (resultsIdentical(stored, rerun)) {
    std::printf("OK: re-simulation with the stored seed reproduces the "
                "stored result exactly\n");
    return 0;
  }
  std::printf("FAIL: re-simulation differs from the stored result\n");
  return 1;
}

// --from / --to take "LANG:GEN" (or just "GEN" for the root language).
std::optional<LanguageStateId> parseState(const std::string& text,
                                          Generation defaultGen) {
  if (text.empty()) return LanguageStateId{0, defaultGen};
  LanguageStateId id;
  std::size_t colon = text.find(':');
  try {
    if (colon == std::string::npos) {
      id.language = 0;
      id.generation = static_cast<Generation>(std::stoul(text));
    } else {
      id.language =
          static_cast<LanguageId>(std::stoul(text.substr(0, colon)));
      id.generation =
          static_cast<Generation>(std::stoul(text.substr(colon + 1)));
    }
  } catch (const std::exception&) {
    return std::nullopt;
  }
  return id;
}

int cmdTranslate(const Args& args) {
  auto maybeResult = loadProject(args);
  if (!maybeResult) return 1;
  const SimulationResult& result = *maybeResult;

  auto from = parseState(args.get("from", "0:0"), 0);
  auto to = parseState(args.get("to"), result.config.generations);
  if (!from || !to) {
    std::fprintf(stderr, "error: --from/--to want LANG:GEN (e.g. 0:800)\n");
    return 1;
  }
  const std::string text = args.get("text");
  if (text.empty()) {
    std::fprintf(stderr, "error: --text \"...\" is required\n");
    return 1;
  }

  TranslationEngine translator(result);
  TranslationResult tr = translator.translate(*from, *to, text);
  if (!tr.ok) {
    std::fprintf(stderr, "error: %s\n", tr.error.c_str());
    return 1;
  }

  std::printf("%s\n", tr.outputIPA.c_str());
  std::printf("\n%s\n", tr.interlinear.c_str());
  std::printf("\nmeaning: %s\n", tr.meaningText.c_str());
  std::printf("confidence: %.2f\n", tr.confidence);
  for (const std::string& w : tr.warnings)
    std::printf("  ! %s\n", w.c_str());
  if (args.has("trace")) {
    std::printf("\ntrace:\n");
    for (const TranslationStep& s : tr.steps)
      std::printf("  %-10s %s\n", s.stage.c_str(), s.detail.c_str());
  }
  if (args.has("json")) std::printf("\n%s\n", clauseToJson(tr.semantics).c_str());
  return 0;
}

int cmdExportSource(const Args& args) {
  auto maybeSource = builtinSource(args.get("builtin"));
  if (!maybeSource) {
    std::fprintf(stderr, "error: unknown builtin '%s' (proto-x|japanese|english)\n",
                 args.get("builtin").c_str());
    return 1;
  }
  Language source = *maybeSource;
  std::string out = args.get("out", "proto_x.json");
  if (!writeFile(out, languageToJson(source))) {
    std::fprintf(stderr, "error: cannot write %s\n", out.c_str());
    return 1;
  }
  std::printf("wrote %s\n", out.c_str());
  return 0;
}

void usage() {
  std::printf(
      "langevolve — language evolution simulator\n\n"
      "usage:\n"
      "  langevolve demo [--builtin proto-x|japanese|english] [--seed S]\n"
      "             [--generations N] [--desc-lang en|ja] [--lang ID]\n"
      "  langevolve simulate [--source lang.json | --builtin NAME]\n"
      "             --out project.json\n"
      "             [--seed S] [--generations N] [--branching 0|1]\n"
      "             [--max-languages N] [--sound-rate X] [--grammar-rate X]\n"
      "             [--lex-rate X] [--threads N] [--desc-lang en|ja]\n"
      "  langevolve inspect <project.json> (--word W | --grammar |\n"
      "             --phonemes [--gen G] | --tree | --timeline [--type T] |\n"
      "             --vocabulary [--from A --to B]) [--lang ID]\n"
      "  langevolve translate <project.json> --from LANG:GEN --to LANG:GEN\n"
      "             --text \"...\" [--trace] [--json]\n"
      "  langevolve verify <project.json> --determinism\n"
      "  langevolve export-source [--builtin NAME] [--out proto_x.json]\n");
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    usage();
    return 1;
  }
  std::string cmd = argv[1];
  Args args = parseArgs(argc, argv, 2);
  try {
    if (cmd == "demo") return cmdDemo(args);
    if (cmd == "simulate") return cmdSimulate(args);
    if (cmd == "inspect") return cmdInspect(args);
    if (cmd == "translate") return cmdTranslate(args);
    if (cmd == "verify") return cmdVerify(args);
    if (cmd == "export-source") return cmdExportSource(args);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
  }
  usage();
  return 1;
}
