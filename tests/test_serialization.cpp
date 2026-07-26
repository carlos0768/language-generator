#include "doctest.h"
#include "lang/EvolutionEngine.h"
#include "lang/ProtoX.h"
#include "lang/Serialization.h"

using namespace lang;

TEST_CASE("language JSON round-trip") {
  Language source = buildProtoX();
  std::string json = languageToJson(source);
  auto loaded = languageFromJson(json);
  REQUIRE(loaded.has_value());
  CHECK(loaded->name == source.name);
  CHECK(loaded->lexicon.size() == source.lexicon.size());
  CHECK(loaded->grammar == source.grammar);
  CHECK(loaded->chains == source.chains);
  CHECK(loaded->lexicon.entries() == source.lexicon.entries());
  // Canonical form: serializing again yields the identical document.
  CHECK(languageToJson(*loaded) == json);
}

TEST_CASE("invalid JSON is rejected, not fatal") {
  CHECK_FALSE(languageFromJson("not json at all").has_value());
  CHECK_FALSE(languageFromJson("{\"name\": 3}").has_value());
  CHECK_FALSE(projectFromJson("[1,2,3]").has_value());
}

TEST_CASE("project JSON round-trip preserves the full simulation") {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 2024;
  cfg.generations = 300;
  cfg.enableBranching = true;
  cfg.maxLanguages = 3;

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(source, cfg);

  std::string json = projectToJson(result);
  auto loaded = projectFromJson(json);
  REQUIRE(loaded.has_value());
  CHECK(resultsIdentical(result, *loaded));

  // Loaded projects answer queries identically.
  for (const LexicalEntry& e : source.lexicon.entries()) {
    CHECK(result.formAt(0, e.meaning, 100) ==
          loaded->formAt(0, e.meaning, 100));
  }
}

TEST_CASE("load-then-resimulate reproduces the stored result (PRD 4.2)") {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 555;
  cfg.generations = 250;

  EvolutionEngine engine;
  SimulationResult original = engine.simulate(source, cfg);

  auto loaded = projectFromJson(projectToJson(original));
  REQUIRE(loaded.has_value());
  SimulationResult rerun = engine.simulate(loaded->source, loaded->config);
  CHECK(resultsIdentical(original, rerun));
}
