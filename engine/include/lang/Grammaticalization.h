#pragma once

#include <string>

#include "lang/Types.h"

namespace lang {

// PRD 14: grammaticalization is a directional cline. Stages only advance.
enum class GrammaticalizationStage : std::uint8_t {
  Lexical = 0,
  FunctionWord,
  Particle,
  Clitic,
  Affix,
  Fossilized,
};

enum class GrammaticalizationTarget : std::uint8_t {
  DefiniteArticle,    // demonstrative "that" -> "the"
  IndefiniteArticle,  // numeral "one" -> "a"
  FutureMarker,       // motion verb "go" -> future tense marker
};

struct GrammaticalizationChain {
  MeaningId source = 0;  // the lexical item undergoing grammaticalization
  GrammaticalizationTarget target = GrammaticalizationTarget::DefiniteArticle;
  GrammaticalizationStage stage = GrammaticalizationStage::Lexical;
  Generation lastAdvancedGen = 0;

  bool operator==(const GrammaticalizationChain&) const = default;
};

const char* grammaticalizationStageName(GrammaticalizationStage s,
                                        DescLang lang = DescLang::English);
const char* grammaticalizationTargetName(GrammaticalizationTarget t,
                                         DescLang lang = DescLang::English);

}  // namespace lang
