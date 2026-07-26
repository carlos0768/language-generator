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
  for (const auto& c : inventory) CHECK(c.id < concepts::kPastMarker);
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
