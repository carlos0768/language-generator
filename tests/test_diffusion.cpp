#include <map>
#include <set>

#include "doctest.h"
#include "lang/EvolutionEngine.h"
#include "lang/ProtoX.h"
#include "lang/Rule.h"

using namespace lang;

TEST_CASE("S-curve adoption is monotone and bounded") {
  Diffusion d;
  d.initialAdoption = 0.05f;
  d.spreadRate = 0.2f;
  d.maxAdoption = 0.9f;

  const double cap = static_cast<double>(d.maxAdoption) + 1e-9;
  double prev = 0.0;
  for (Generation g = 0; g < 200; ++g) {
    double a = d.adoptionAt(g);
    CHECK(a >= prev);   // monotone non-decreasing
    CHECK(a <= cap);    // bounded by maxAdoption
    prev = a;
  }
  CHECK(d.adoptionAt(0) == doctest::Approx(0.05));
  CHECK(d.adoptionAt(150) == doctest::Approx(0.9).epsilon(0.01));
}

TEST_CASE("maxAdoption below 1 leaves residue") {
  Diffusion d;
  d.initialAdoption = 0.1f;
  d.spreadRate = 0.5f;
  d.maxAdoption = 0.6f;
  CHECK(d.adoptionAt(1000) <= static_cast<double>(d.maxAdoption) + 1e-9);
}

TEST_CASE("lexical diffusion spreads word by word, not all at once") {
  // In a full simulation, a rule's applications must span multiple
  // generations (S-curve), rather than hitting every word in one step.
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 99;
  cfg.generations = 300;
  cfg.enableBranching = false;
  cfg.lexicalReplacementRate = 0.0;  // isolate sound change
  cfg.grammarChangeRate = 0.0;

  EvolutionEngine engine;
  SimulationResult result = engine.simulate(source, cfg);

  // Group sound-change derivation steps by rule. A rule that reaches a
  // substantial part of the lexicon must not have hit all of it in one step.
  // (A rule matching only a handful of words legitimately can: their S-curve
  // thresholds are adjacent, so one generation covers them all.)
  std::map<RuleId, std::set<Generation>> gensByRule;
  std::map<RuleId, int> wordsByRule;
  for (const DerivationTimeline& tl : result.nodes[0].wordTimelines) {
    for (const DerivationStep& s : tl.steps) {
      if (s.rule == kNoRule) continue;
      gensByRule[s.rule].insert(s.gen);
      wordsByRule[s.rule]++;
    }
  }
  bool sawSpread = false;
  for (const auto& [rule, gens] : gensByRule) {
    if (wordsByRule[rule] >= 20) {
      // Broad rules climb the S-curve over many generations, not one.
      CHECK(gens.size() >= 5);
      if (gens.size() >= 5) sawSpread = true;
    }
  }
  CHECK(sawSpread);  // the run must contain at least one diffusing rule
}
