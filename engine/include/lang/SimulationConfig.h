#pragma once

#include <array>
#include <cstdint>

#include "lang/Rule.h"

namespace lang {

// PRD 17/18. Same source + config + seed must always produce the same result.
struct SimulationConfig {
  std::uint64_t seed = 42;
  std::uint32_t generations = 400;

  // Intensity multipliers (1.0 = default).
  double soundChangeRate = 1.0;    // expected new sound-change rules per time
  double grammarChangeRate = 1.0;  // case merger / word order / gramm. speed
  double lexicalReplacementRate = 1.0;  // word replacement frequency

  bool enableBranching = true;
  double branchingRate = 0.004;  // per-language per-generation split chance
  std::uint32_t maxLanguages = 4;

  // Advanced: enable/disable individual change categories (PRD 17).
  std::array<bool, kNumCategories> categoryEnabled = [] {
    std::array<bool, kNumCategories> a{};
    a.fill(true);
    return a;
  }();

  // Language of generated descriptions/explanations (English default keeps
  // CLI output and docs stable; the macOS app requests Japanese).
  DescLang descLanguage = DescLang::English;

  // Execution only — MUST NOT affect results (verified by tests).
  // 0 = use hardware concurrency.
  std::uint32_t threads = 0;
};

}  // namespace lang
