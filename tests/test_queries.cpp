#include <algorithm>

#include "doctest.h"
#include "lang/EvolutionEngine.h"
#include "lang/Phonemes.h"
#include "lang/ProtoX.h"

using namespace lang;

namespace {

SimulationResult branchyRun() {
  Language source = buildProtoX();
  SimulationConfig cfg;
  cfg.seed = 909090;
  cfg.generations = 400;
  cfg.enableBranching = true;
  cfg.branchingRate = 0.01;
  cfg.maxLanguages = 4;
  EvolutionEngine engine;
  return engine.simulate(source, cfg);
}

}  // namespace

TEST_CASE("formAt equals sequential replay of the derivation chain") {
  SimulationResult result = branchyRun();

  for (const LanguageNode& n : result.nodes) {
    if (!n.isLeaf()) continue;
    for (const LexicalEntry& e : result.source.lexicon.entries()) {
      std::vector<DerivationStep> chain =
          result.derivationChain(n.id, e.meaning);
      REQUIRE_FALSE(chain.empty());
      // formAt(G) means "after all changes of generation G", so compare
      // against the LAST chain step of each generation (a word may change
      // more than once in one generation, e.g. rule adoption followed by
      // replacement).
      for (std::size_t i = 0; i < chain.size(); ++i) {
        if (i + 1 < chain.size() && chain[i + 1].gen == chain[i].gen) continue;
        CHECK(result.formAt(n.id, e.meaning, chain[i].gen) == chain[i].result);
      }
      // And at the very end, formAt == the final materialized lexicon.
      const LexicalEntry* fin = n.finalState.lexicon.find(e.meaning);
      REQUIRE(fin != nullptr);
      CHECK(result.formAt(n.id, e.meaning, n.endGen) == fin->form);
    }
  }
}

TEST_CASE("queries before a branch's birth delegate to the parent") {
  SimulationResult result = branchyRun();
  REQUIRE(result.nodes.size() > 1);

  const LanguageNode& child = result.nodes[1];
  Generation beforeBirth = child.birthGen / 2;
  for (const LexicalEntry& e : result.source.lexicon.entries()) {
    CHECK(result.formAt(child.id, e.meaning, beforeBirth) ==
          result.formAt(0, e.meaning, beforeBirth));
  }
  CHECK(result.inventoryAt(child.id, beforeBirth) ==
        result.inventoryAt(0, beforeBirth));
}

TEST_CASE("languagesAt reflects the split topology") {
  SimulationResult result = branchyRun();
  REQUIRE(result.nodes.size() >= 3);

  // At generation 0 only the root is alive.
  CHECK(result.languagesAt(0) == std::vector<LanguageId>{0});

  // After the first split the root is gone and its children are alive.
  Generation split = result.nodes[0].endGen;
  std::vector<LanguageId> after = result.languagesAt(split);
  CHECK(std::find(after.begin(), after.end(), 0u) == after.end());
  for (LanguageId c : result.nodes[0].children) {
    CHECK(std::find(after.begin(), after.end(), c) != after.end());
  }
}

TEST_CASE("grammarAt walks snapshots; initial grammar at gen 0") {
  SimulationResult result = branchyRun();
  const Grammar* g0 = result.grammarAt(0, 0);
  REQUIRE(g0 != nullptr);
  CHECK(g0->wordOrder == WordOrder::SOV);
  CHECK(g0->caseSystem.cases.size() == 6);
  CHECK(g0->articleSystem == ArticleSystem::None);

  // Any leaf can answer for any generation in [0, end].
  for (const LanguageNode& n : result.nodes) {
    if (!n.isLeaf()) continue;
    for (Generation g = 0; g <= n.endGen; g += 50) {
      CHECK(result.grammarAt(n.id, g) != nullptr);
    }
  }
}

TEST_CASE("inventoryAt tracks phoneme creation/loss over time") {
  SimulationResult result = branchyRun();
  std::vector<PhonemeId> initial = result.inventoryAt(0, 0);
  CHECK_FALSE(initial.empty());

  // The initial inventory must contain exactly the source phonemes.
  CHECK(initial == result.source.activeInventory());

  // Inventory queries at any time return a sorted, deduplicated set.
  for (const LanguageNode& n : result.nodes) {
    std::vector<PhonemeId> inv = result.inventoryAt(n.id, n.endGen);
    CHECK(std::is_sorted(inv.begin(), inv.end()));
    CHECK(std::adjacent_find(inv.begin(), inv.end()) == inv.end());
  }
}

TEST_CASE("eventsFor includes inherited ancestor events in order") {
  SimulationResult result = branchyRun();
  REQUIRE(result.nodes.size() > 1);
  LanguageId leaf = 0;
  for (const LanguageNode& n : result.nodes)
    if (n.isLeaf()) leaf = n.id;

  std::vector<EventId> ids = result.eventsFor(leaf);
  CHECK_FALSE(ids.empty());
  Generation prev = 0;
  bool sawRootEvent = false;
  for (EventId id : ids) {
    const EvolutionEvent& e = result.events[id];
    CHECK(e.generation >= prev);  // chronological
    prev = e.generation;
    if (e.language == 0) sawRootEvent = true;
  }
  CHECK(sawRootEvent);  // ancestor history is inherited
}
