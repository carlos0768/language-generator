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

TEST_CASE("Japanese description language bakes localized text") {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 20260726;
  cfg.generations = 400;
  cfg.enableBranching = false;
  cfg.descLanguage = DescLang::Japanese;

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(source, cfg);

  bool sawJapaneseSoundChange = false;
  for (const EvolutionEvent& e : result.events) {
    if (e.type == EventType::SoundChange &&
        e.description.find("音変化") != std::string::npos) {
      sawJapaneseSoundChange = true;
      break;
    }
  }
  CHECK(sawJapaneseSoundChange);

  // The language setting is part of the config and must round-trip.
  auto loaded = projectFromJson(projectToJson(result));
  REQUIRE(loaded.has_value());
  CHECK(loaded->config.descLanguage == DescLang::Japanese);
  SimulationResult rerun = engine.simulate(loaded->source, loaded->config);
  CHECK(resultsIdentical(result, rerun));

  // Descriptions differ by language, but the linguistic content must not:
  // the same seed with English descriptions produces identical final forms.
  SimulationConfig en = cfg;
  en.descLanguage = DescLang::English;
  SimulationResult enResult = engine.simulate(source, en);
  REQUIRE(enResult.nodes.size() == result.nodes.size());
  CHECK(enResult.nodes[0].finalState.lexicon.entries() ==
        result.nodes[0].finalState.lexicon.entries());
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
