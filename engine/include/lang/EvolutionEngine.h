#pragma once

#include "lang/LanguageModel.h"
#include "lang/SimulationConfig.h"
#include "lang/SimulationResult.h"

namespace lang {

// PRD 18. Deterministic: same (source, config, seed) -> identical result,
// regardless of thread count.
class EvolutionEngine {
 public:
  SimulationResult simulate(const Language& source,
                            const SimulationConfig& config);
};

}  // namespace lang
