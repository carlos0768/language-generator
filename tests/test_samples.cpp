#include "doctest.h"
#include "lang/EvolutionEngine.h"
#include "lang/Phonemes.h"
#include "lang/ProtoX.h"
#include "lang/SampleLanguages.h"
#include "lang/Serialization.h"

using namespace lang;

TEST_CASE("all builtin source languages are well-formed") {
  for (const Language& l : {buildProtoX(), buildJapanese(), buildEnglish()}) {
    CAPTURE(l.name);
    CHECK(l.lexicon.size() >= 30);
    // Every form renders and no phoneme is invalid.
    for (const LexicalEntry& e : l.lexicon.entries()) {
      CHECK_FALSE(e.form.empty());
      for (PhonemeId id : e.form) CHECK(id != kInvalidPhoneme);
      CHECK_FALSE(formToString(e.form).empty());
    }
    // Chains reference existing meanings.
    for (const GrammaticalizationChain& c : l.chains) {
      CHECK(l.lexicon.find(c.source) != nullptr);
    }
    // Language JSON round-trip.
    auto loaded = languageFromJson(languageToJson(l));
    REQUIRE(loaded.has_value());
    CHECK(loaded->lexicon.entries() == l.lexicon.entries());
    CHECK(loaded->grammar == l.grammar);
  }
}

TEST_CASE("Japanese source: SOV with particle case system that can erode") {
  Language ja = buildJapanese();
  CHECK(ja.grammar.wordOrder == WordOrder::SOV);
  CHECK(ja.grammar.caseSystem.cases.size() == 6);
  CHECK(ja.grammar.articleSystem == ArticleSystem::None);
  CHECK(ja.grammar.grammaticalGenders == 0);

  SimulationConfig cfg;
  cfg.seed = 483294;
  cfg.generations = 600;
  cfg.enableBranching = false;
  cfg.descLanguage = DescLang::Japanese;

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(ja, cfg);
  CHECK(result.nodes[0].finalState.grammar.caseSystem.cases.size() < 6);

  // Deterministic like every other source.
  SimulationResult again = engine.simulate(ja, cfg);
  CHECK(resultsIdentical(result, again));
}

TEST_CASE("English source: SVO, articles, residual genitive") {
  Language en = buildEnglish();
  CHECK(en.grammar.wordOrder == WordOrder::SVO);
  CHECK(en.grammar.articleSystem == ArticleSystem::Both);
  CHECK(en.grammar.caseSystem.cases.size() == 2);
  // Zero nominative ending, overt genitive.
  const Paradigm& p = en.grammar.caseSystem.paradigms[0];
  CHECK(p.endings[static_cast<std::size_t>(GCase::Nominative)].empty());
  CHECK_FALSE(p.endings[static_cast<std::size_t>(GCase::Genitive)].empty());

  SimulationConfig cfg;
  cfg.seed = 7;
  cfg.generations = 400;
  cfg.enableBranching = false;
  EvolutionEngine engine;
  SimulationResult result = engine.simulate(en, cfg);
  CHECK_FALSE(result.events.empty());
}

TEST_CASE("Japanese descLanguage names first-level splits natively") {
  Language ja = buildJapanese();
  SimulationConfig cfg;
  cfg.seed = 42;
  cfg.generations = 200;
  cfg.enableBranching = true;
  cfg.maxLanguages = 2;
  cfg.descLanguage = DescLang::Japanese;

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(ja, cfg);
  REQUIRE(result.nodes.size() >= 3);
  CHECK(result.nodes[1].name == "北日本語");
  CHECK(result.nodes[2].name == "南日本語");
}
