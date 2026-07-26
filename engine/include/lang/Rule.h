#pragma once

#include <cmath>
#include <string>
#include <vector>

#include "lang/Features.h"
#include "lang/Types.h"

namespace lang {

// PRD 9: the required sound-change categories.
enum class SCCategory : std::uint8_t {
  Lenition,
  Fortition,
  Palatalization,
  Assimilation,
  FinalDeletion,
  VowelRaising,
  VowelLowering,
  VowelFronting,
  VowelReduction,
  Epenthesis,
  Metathesis,
  Nasalization,
};
inline constexpr std::size_t kNumCategories = 12;

const char* categoryName(SCCategory c, DescLang lang = DescLang::English);

// One slot of a contextual environment. Environments like V_V, _#, _[front
// vowel], C_C are sequences of slots before/after the target segment.
struct EnvSlot {
  enum class Kind : std::uint8_t { Segment, WordBoundary } kind = Kind::Segment;
  FeatureMatcher matcher;  // used when kind == Segment
};

struct Environment {
  std::vector<EnvSlot> before;  // immediately preceding, left to right
  std::vector<EnvSlot> after;   // immediately following, left to right

  static Environment intervocalic() {  // V_V
    Environment e;
    e.before.push_back({EnvSlot::Kind::Segment, FeatureMatcher::anyVowel()});
    e.after.push_back({EnvSlot::Kind::Segment, FeatureMatcher::anyVowel()});
    return e;
  }
  static Environment wordFinal() {  // _#
    Environment e;
    e.after.push_back({EnvSlot::Kind::WordBoundary, {}});
    return e;
  }
  static Environment wordInitial() {  // #_
    Environment e;
    e.before.push_back({EnvSlot::Kind::WordBoundary, {}});
    return e;
  }
  static Environment beforeSegment(FeatureMatcher m) {  // _X
    Environment e;
    e.after.push_back({EnvSlot::Kind::Segment, m});
    return e;
  }
  static Environment afterSegment(FeatureMatcher m) {  // X_
    Environment e;
    e.before.push_back({EnvSlot::Kind::Segment, m});
    return e;
  }
};

// Extra positional condition used to approximate stress-sensitive rules
// ("unstressed vowel reduction") without a full stress model: initial-syllable
// vowels are treated as stressed (fixed initial stress assumption).
enum class PositionReq : std::uint8_t {
  Any,
  NonInitialVowel,  // target vowel is not the word's first vowel
};

struct Transformation {
  enum class Kind : std::uint8_t {
    SetFeatures,       // apply FeatureDelta to the target segment
    DeleteSegment,     // remove the target segment
    Insert,            // insert a segment after (or before) the target
    Metathesize,       // swap the target with its left neighbor (CVr -> CrV)
    CopyFromNeighbor,  // assimilation: copy selected features from a neighbor
  };
  Kind kind = Kind::SetFeatures;
  FeatureDelta set;         // SetFeatures
  Features inserted;        // Insert
  bool insertAfter = true;  // Insert: after target (true) or before (false)
  bool copyFromLeft = false;  // CopyFromNeighbor: which neighbor
  bool copyPlace = false, copyManner = false, copyVoicing = false;
};

// PRD 10: S-curve lexical diffusion. A rule spreads through the vocabulary
// word by word (most frequent words first) instead of applying everywhere at
// once.
struct Diffusion {
  float initialAdoption = 0.05f;  // adoption fraction at rule birth
  float spreadRate = 0.25f;       // logistic growth rate per generation
  float maxAdoption = 1.0f;       // ceiling (< 1 leaves irregular residue)

  // Logistic curve through (0, initialAdoption) saturating at maxAdoption.
  double adoptionAt(Generation generationsSinceBirth) const {
    double p0 = std::max(1e-4, static_cast<double>(initialAdoption));
    double k = static_cast<double>(maxAdoption);
    if (p0 >= k) return k;
    double a = (k - p0) / p0;
    return k / (1.0 + a * std::exp(-static_cast<double>(spreadRate) *
                                   static_cast<double>(generationsSinceBirth)));
  }
};

// PRD 9: target, environment, transformation, probability, spread rate,
// active time range.
struct SoundChangeRule {
  RuleId id = kNoRule;
  SCCategory category = SCCategory::Lenition;
  FeatureMatcher target;
  Environment env;
  PositionReq position = PositionReq::Any;
  Transformation transform;
  float probability = 1.0f;  // sampling weight at instantiation time
  Diffusion diffusion;
  Generation startGen = 0;
  Generation endGen = 0;
  std::string description;  // auto-generated, human readable
};

}  // namespace lang
