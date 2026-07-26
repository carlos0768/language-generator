#include "doctest.h"
#include "lang/EvolutionEngine.h"
#include "lang/ProtoX.h"
#include "lang/Rng.h"
#include "lang/Serialization.h"

using namespace lang;

TEST_CASE("Rng produces a stable, portable stream") {
  // Pinned values: if these change, saved seeds no longer reproduce old
  // simulations. splitmix64 with hand-rolled unit/bounded conversions.
  Rng rng(42);
  CHECK(rng.next() == 0xBDD732262FEB6E95ULL);

  Rng r2(42);
  Rng r3(42);
  for (int i = 0; i < 1000; ++i) CHECK(r2.next() == r3.next());

  // unit() in [0,1); below(n) in [0,n).
  Rng r4(7);
  for (int i = 0; i < 1000; ++i) {
    double u = r4.unit();
    CHECK(u >= 0.0);
    CHECK(u < 1.0);
    CHECK(r4.below(10) < 10);
  }

  // derive() yields an independent stream without consuming the parent.
  Rng parent(123);
  Rng a = parent.derive(1);
  Rng b = parent.derive(2);
  Rng a2 = parent.derive(1);
  CHECK(a.next() == a2.next());
  CHECK(a.next() != b.next());
}

TEST_CASE("same (source, config, seed) -> identical result") {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 483294;
  cfg.generations = 250;
  cfg.enableBranching = true;
  cfg.maxLanguages = 3;

  EvolutionEngine engine;
  SimulationResult a = engine.simulate(source, cfg);
  SimulationResult b = engine.simulate(source, cfg);
  CHECK(resultsIdentical(a, b));
}

TEST_CASE("different seeds -> different histories") {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.generations = 250;
  cfg.seed = 1;
  EvolutionEngine engine;
  SimulationResult a = engine.simulate(source, cfg);
  cfg.seed = 2;
  SimulationResult b = engine.simulate(source, cfg);
  CHECK_FALSE(resultsIdentical(a, b));
}

TEST_CASE("thread count does not affect results") {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 777;
  cfg.generations = 300;
  cfg.enableBranching = true;
  cfg.maxLanguages = 4;
  cfg.branchingRate = 0.02;  // force several concurrent branches

  EvolutionEngine engine;
  cfg.threads = 1;
  SimulationResult serial = engine.simulate(source, cfg);
  cfg.threads = 4;
  SimulationResult parallel = engine.simulate(source, cfg);

  // `threads` is execution-only: normalize it before comparing.
  parallel.config.threads = serial.config.threads;
  CHECK(resultsIdentical(serial, parallel));
  CHECK(serial.nodes.size() > 1);  // branching actually happened
}

TEST_CASE("a branch's stream is a pure function of its identity") {
  // Simulating with branching produces, for the shared prefix (the root
  // language before the split), exactly the same events as a run without
  // branching: sibling existence never perturbs another branch's stream.
  Language source = buildProtoX();
  SimulationConfig with;
  with.seed = 4242;
  with.generations = 300;
  with.enableBranching = true;
  with.branchingRate = 0.01;
  with.maxLanguages = 4;

  SimulationConfig without = with;
  without.enableBranching = false;

  EvolutionEngine engine;
  SimulationResult a = engine.simulate(source, with);
  SimulationResult b = engine.simulate(source, without);

  REQUIRE(a.nodes.size() > 1);
  Generation splitGen = a.nodes[0].endGen;
  REQUIRE(splitGen < with.generations);

  // Root branch events before the split must match 1:1 (excluding the split
  // event itself, which only exists in the branching run).
  std::vector<std::string> withRoot, withoutRoot;
  for (const EvolutionEvent& e : a.events) {
    if (e.language == 0 && e.type != EventType::LanguageSplit)
      withRoot.push_back(std::to_string(e.generation) + "|" + e.description);
  }
  for (const EvolutionEvent& e : b.events) {
    if (e.language == 0 && e.generation < splitGen)
      withoutRoot.push_back(std::to_string(e.generation) + "|" + e.description);
  }
  CHECK(withRoot == withoutRoot);
}
