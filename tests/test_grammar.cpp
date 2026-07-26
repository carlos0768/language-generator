#include <map>
#include <string>

#include "doctest.h"
#include "lang/EvolutionEngine.h"
#include "lang/GrammarCoupling.h"
#include "lang/Phonemes.h"
#include "lang/ProtoX.h"

using namespace lang;

namespace {

PhonemicForm ipa(const char* s) {
  auto f = parseForm(s);
  REQUIRE(f.has_value());
  return *f;
}

CaseSystem twoCaseSystem(const char* nomEnding, const char* accEnding) {
  CaseSystem cs;
  cs.cases = {GCase::Nominative, GCase::Accusative};
  Paradigm p;
  p.declensionClass = 0;
  if (*nomEnding)
    p.endings[static_cast<std::size_t>(GCase::Nominative)] = ipa(nomEnding);
  if (*accEnding)
    p.endings[static_cast<std::size_t>(GCase::Accusative)] = ipa(accEnding);
  cs.paradigms = {p};
  return cs;
}

}  // namespace

TEST_CASE("homophony analysis detects identical endings") {
  CaseSystem distinct = twoCaseSystem("s", "m");
  HomophonyAnalysis a = analyzeHomophony(distinct);
  CHECK(a.fullPairs.empty());
  CHECK(a.avgDistinctForms == doctest::Approx(2.0));

  CaseSystem merged = twoCaseSystem("s", "s");
  HomophonyAnalysis b = analyzeHomophony(merged);
  REQUIRE(b.fullPairs.size() == 1);
  // Loser is the higher (less core) case: accusative merges into nominative.
  CHECK(b.fullPairs[0].first == GCase::Accusative);
  CHECK(b.fullPairs[0].second == GCase::Nominative);
  CHECK(b.avgDistinctForms == doctest::Approx(1.0));
}

TEST_CASE("partial homophony across declensions") {
  CaseSystem cs = twoCaseSystem("s", "s");
  Paradigm p2;
  p2.declensionClass = 1;
  p2.endings[static_cast<std::size_t>(GCase::Nominative)] = ipa("os");
  p2.endings[static_cast<std::size_t>(GCase::Accusative)] = ipa("om");
  cs.paradigms.push_back(p2);

  HomophonyAnalysis a = analyzeHomophony(cs);
  CHECK(a.fullPairs.empty());  // only 1 of 2 paradigms is syncretic
  REQUIRE(a.partialPairs.size() == 1);
  CHECK(a.partialPairs[0].first == GCase::Accusative);
}

TEST_CASE("mergeCase removes the loser") {
  CaseSystem cs = twoCaseSystem("s", "s");
  mergeCase(cs, GCase::Accusative, GCase::Nominative);
  CHECK(cs.cases == std::vector<GCase>{GCase::Nominative});
  CHECK(cs.paradigms[0]
            .endings[static_cast<std::size_t>(GCase::Accusative)]
            .empty());
}

TEST_CASE("caseSystemExhausted when the last case is unmarked everywhere") {
  CaseSystem cs = twoCaseSystem("s", "m");
  CHECK_FALSE(caseSystemExhausted(cs));
  mergeCase(cs, GCase::Accusative, GCase::Nominative);
  CHECK_FALSE(caseSystemExhausted(cs));  // nominative still marked by -s
  cs.paradigms[0].endings[static_cast<std::size_t>(GCase::Nominative)].clear();
  CHECK(caseSystemExhausted(cs));
}

TEST_CASE("erosion-driven case merger fires CaseLoss with causes") {
  // Long, sound-change-heavy, grammar-enabled run: the six-case system of
  // Proto-X must lose cases through ending erosion, and every CaseLoss event
  // must be traceable (PRD 23: the UI explains WHY).
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 20260726;
  cfg.generations = 800;
  cfg.enableBranching = false;
  cfg.soundChangeRate = 1.5;

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(source, cfg);

  int caseLoss = 0;
  for (const EvolutionEvent& e : result.events) {
    if (e.type != EventType::CaseLoss) continue;
    ++caseLoss;
    CHECK_FALSE(e.description.empty());
  }
  CHECK(caseLoss > 0);

  const Grammar& final = result.nodes[0].finalState.grammar;
  CHECK(final.caseSystem.cases.size() < 6);
}

TEST_CASE("word order shifts to SVO only after case erosion, with causes") {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 31337;
  cfg.generations = 1500;
  cfg.enableBranching = false;
  cfg.soundChangeRate = 1.5;
  cfg.grammarChangeRate = 1.5;

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(source, cfg);

  bool sawShift = false;
  for (const EvolutionEvent& e : result.events) {
    if (e.type != EventType::WordOrderShift) continue;
    sawShift = true;
    // The shift must happen when at most 2 cases remained.
    const Grammar* g = result.grammarAt(0, e.generation);
    REQUIRE(g != nullptr);
    CHECK(g->caseSystem.cases.size() <= 2);
    CHECK(g->wordOrder == WordOrder::SVO);
    // And it must cite the case mergers that caused it.
    CHECK_FALSE(e.causes.empty());
    for (EventId c : e.causes) {
      CHECK(result.events[c].type == EventType::CaseLoss);
    }
  }
  // With these rates a shift is overwhelmingly likely; if this flakes for a
  // seed, pick another — the run is deterministic.
  CHECK(sawShift);
}

TEST_CASE("grammaticalization is directional and updates grammar") {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 5150;
  cfg.generations = 1200;
  cfg.enableBranching = false;
  cfg.grammarChangeRate = 2.0;

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(source, cfg);

  // Directionality: each chain's stage in successive grammar snapshots may
  // only stay or advance, never regress. The snapshots don't store chains, so
  // count Grammaticalization events per chain source: with 5 stages above
  // Lexical, a source can advance at most 5 times.
  const LanguageNode& root = result.nodes[0];
  std::map<std::string, int> advancesPerItem;
  for (const EvolutionEvent& e : result.events) {
    if (e.type != EventType::Grammaticalization) continue;
    // Description begins "Grammaticalization: 'GLOSS' ..."
    auto from = e.description.find('\'');
    auto to = e.description.find('\'', from + 1);
    REQUIRE(from != std::string::npos);
    advancesPerItem[e.description.substr(from + 1, to - from - 1)]++;
  }
  for (const auto& [item, advances] : advancesPerItem) {
    CAPTURE(item);
    CHECK(advances <= 5);  // Lexical -> Fossilized is exactly 5 advances
  }

  // With rate 2.0 over 1200 generations the article chains must have
  // activated: Proto-X starts with no articles.
  const Grammar& endGrammar = root.finalState.grammar;
  CHECK(endGrammar.articleSystem != ArticleSystem::None);
  CHECK(endGrammar.tenseSystem == TenseSystem::PresentPastFuture);
}
