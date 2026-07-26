#pragma once

#include <optional>
#include <vector>

#include "lang/Rng.h"
#include "lang/Rule.h"
#include "lang/SimulationConfig.h"
#include "lang/Types.h"

namespace lang {

// PRD 9 + plan: the >= 11 sound-change categories are parameterized rule
// GENERATORS, not a fixed rule list. Each generator samples concrete
// parameters (which stops lenite, which vowel raises, ...) from the phonemes
// actually present in the language, using the branch RNG — so different
// seeds and branches diverge plausibly.
class RuleLibrary {
 public:
  // Picks an enabled category, weighted by plausibility.
  std::optional<SCCategory> sampleCategory(const SimulationConfig& config,
                                           Rng& rng) const;

  // Instantiates a concrete rule of the category against the active phoneme
  // inventory. Returns nullopt when the category is not applicable (e.g. no
  // voiceless stops to lenite). The returned rule has no id and no time range
  // set — the engine assigns those. `lang` selects the language of the
  // generated human-readable description.
  std::optional<SoundChangeRule> instantiate(
      SCCategory category, const std::vector<PhonemeId>& inventory, Rng& rng,
      DescLang lang = DescLang::English) const;
};

}  // namespace lang
