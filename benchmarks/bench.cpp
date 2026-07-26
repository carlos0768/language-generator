// PRD 29 performance target: 10,000 vocabulary items x 1,000 evolutionary
// steps x 10 descendant languages should run interactively.

#include <chrono>
#include <cstdio>

#include "lang/EvolutionEngine.h"
#include "lang/ProtoX.h"
#include "lang/Rng.h"

using namespace lang;
using Clock = std::chrono::steady_clock;

namespace {

// Expands Proto-X to `count` entries by synthesizing extra vocabulary from
// its phoneme inventory (deterministic).
Language bigLanguage(std::size_t count) {
  Language l = buildProtoX();
  std::vector<PhonemeId> inv = l.activeInventory();
  std::vector<PhonemeId> consonants, vowels;
  for (PhonemeId id : inv) (isVowel(id) ? vowels : consonants).push_back(id);

  Rng rng(1234);
  MeaningId next = 1000;
  while (l.lexicon.size() < count) {
    LexicalEntry e;
    e.meaning = next++;
    e.gloss = "w" + std::to_string(e.meaning);
    std::uint32_t syllables = 1 + rng.below(3);
    for (std::uint32_t s = 0; s < syllables; ++s) {
      e.form.push_back(
          consonants[rng.below(static_cast<std::uint32_t>(consonants.size()))]);
      e.form.push_back(
          vowels[rng.below(static_cast<std::uint32_t>(vowels.size()))]);
    }
    e.wordClass = WordClass::Noun;
    e.frequency = static_cast<float>(rng.unit());
    e.declensionClass = static_cast<std::uint16_t>(rng.below(2));
    l.lexicon.add(std::move(e));
  }
  return l;
}

double runOnce(const Language& source, const SimulationConfig& cfg,
               const char* label) {
  EvolutionEngine engine;
  auto t0 = Clock::now();
  SimulationResult result = engine.simulate(source, cfg);
  auto t1 = Clock::now();
  double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

  std::size_t steps = 0;
  for (const auto& n : result.nodes)
    for (const auto& tl : n.wordTimelines) steps += tl.steps.size();
  std::printf(
      "%-28s %8.1f ms | %zu languages, %zu rules, %zu events, %zu recorded "
      "word changes\n",
      label, ms, result.nodes.size(), result.rules.size(),
      result.events.size(), steps);
  return ms;
}

}  // namespace

int main() {
  std::printf("Language Evolution Simulator benchmark\n\n");

  {
    Language source = buildProtoX();
    SimulationConfig cfg;
    cfg.seed = 42;
    cfg.generations = 800;
    cfg.maxLanguages = 3;
    runOnce(source, cfg, "demo-size (33w x 800g x 3L)");
  }

  {
    Language source = bigLanguage(10'000);
    SimulationConfig cfg;
    cfg.seed = 42;
    cfg.generations = 1'000;
    cfg.enableBranching = true;
    cfg.branchingRate = 0.02;
    cfg.maxLanguages = 10;

    cfg.threads = 1;
    runOnce(source, cfg, "PRD target, serial");
    cfg.threads = 0;
    double ms = runOnce(source, cfg, "PRD target, parallel");
    std::printf("\nPRD 29 target (10k words x 1k steps x 10 languages): "
                "%s on this machine\n",
                ms < 5000 ? "interactive" : "needs optimization");
  }
  return 0;
}
