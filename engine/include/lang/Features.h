#pragma once

#include <optional>

#include "lang/Types.h"

namespace lang {

// Phonemes are represented as phonological feature bundles, not strings
// (PRD 7). This enables generalized sound changes such as "voiceless velar
// stop -> postalveolar affricate before front vowels" instead of listing
// k -> tS / _i, k -> tS / _e, ... individually.

enum class SegType : std::uint8_t { Consonant = 0, Vowel = 1 };

enum class Place : std::uint8_t {
  None = 0,
  Bilabial,
  Labiodental,
  Dental,
  Alveolar,
  Postalveolar,
  Palatal,
  Velar,
  Uvular,
  Glottal,
};

enum class Manner : std::uint8_t {
  None = 0,
  Stop,
  Affricate,
  Fricative,
  Nasal,
  Trill,
  Tap,
  Lateral,
  Approximant,
};

enum class Height : std::uint8_t {
  None = 0,
  Close,
  NearClose,
  CloseMid,
  Mid,
  OpenMid,
  NearOpen,
  Open,
};

enum class Backness : std::uint8_t { None = 0, Front, Central, Back };

struct Features {
  SegType type = SegType::Consonant;
  // Consonant features.
  Place place = Place::None;
  Manner manner = Manner::None;
  bool voiced = false;
  bool aspirated = false;
  // Vowel features (nasal applies to both: nasal consonant flag is unused
  // because Manner::Nasal covers it; on vowels it means nasalized).
  bool nasal = false;
  Height height = Height::None;
  Backness backness = Backness::None;
  bool rounded = false;
  bool isLong = false;

  bool isVowel() const { return type == SegType::Vowel; }
  bool isConsonant() const { return type == SegType::Consonant; }

  bool operator==(const Features&) const = default;
};

// PhonemeId IS the packed feature bundle. Encoding features directly into the
// 16-bit id makes id<->features conversion a pure function with no lookup
// table, which removes all shared mutable state between concurrently
// simulated branches (critical for parallel determinism) and satisfies the
// PRD's "compact integer identifiers" requirement.
//
// Layout (bit 15 = segment type):
//   Consonant (bit15=0): place[0..3] manner[4..7] voiced[8] aspirated[9] nasal[10]
//   Vowel     (bit15=1): height[0..2] backness[3..4] rounded[5] long[6] nasal[7]
inline PhonemeId encode(const Features& f) {
  if (f.type == SegType::Consonant) {
    return static_cast<PhonemeId>(
        (static_cast<unsigned>(f.place) & 0xF) |
        ((static_cast<unsigned>(f.manner) & 0xF) << 4) |
        (static_cast<unsigned>(f.voiced) << 8) |
        (static_cast<unsigned>(f.aspirated) << 9) |
        (static_cast<unsigned>(f.nasal) << 10));
  }
  return static_cast<PhonemeId>(
      0x8000u |
      (static_cast<unsigned>(f.height) & 0x7) |
      ((static_cast<unsigned>(f.backness) & 0x3) << 3) |
      (static_cast<unsigned>(f.rounded) << 5) |
      (static_cast<unsigned>(f.isLong) << 6) |
      (static_cast<unsigned>(f.nasal) << 7));
}

inline Features decode(PhonemeId id) {
  Features f;
  if (id & 0x8000u) {
    f.type = SegType::Vowel;
    f.height = static_cast<Height>(id & 0x7);
    f.backness = static_cast<Backness>((id >> 3) & 0x3);
    f.rounded = (id >> 5) & 1;
    f.isLong = (id >> 6) & 1;
    f.nasal = (id >> 7) & 1;
  } else {
    f.type = SegType::Consonant;
    f.place = static_cast<Place>(id & 0xF);
    f.manner = static_cast<Manner>((id >> 4) & 0xF);
    f.voiced = (id >> 8) & 1;
    f.aspirated = (id >> 9) & 1;
    f.nasal = (id >> 10) & 1;
  }
  return f;
}

inline bool isVowel(PhonemeId id) { return (id & 0x8000u) != 0; }
inline bool isConsonant(PhonemeId id) { return (id & 0x8000u) == 0 && id != kInvalidPhoneme; }

// Partial feature bundle: every set field must match. This is the predicate
// for natural classes ("front vowel", "voiceless velar stop", ...).
struct FeatureMatcher {
  std::optional<SegType> type;
  std::optional<Place> place;
  std::optional<Manner> manner;
  std::optional<bool> voiced;
  std::optional<bool> aspirated;
  std::optional<bool> nasal;
  std::optional<Height> height;
  std::optional<Backness> backness;
  std::optional<bool> rounded;
  std::optional<bool> isLong;

  bool matches(const Features& f) const {
    if (type && *type != f.type) return false;
    if (place && *place != f.place) return false;
    if (manner && *manner != f.manner) return false;
    if (voiced && *voiced != f.voiced) return false;
    if (aspirated && *aspirated != f.aspirated) return false;
    if (nasal && *nasal != f.nasal) return false;
    if (height && *height != f.height) return false;
    if (backness && *backness != f.backness) return false;
    if (rounded && *rounded != f.rounded) return false;
    if (isLong && *isLong != f.isLong) return false;
    return true;
  }

  bool matches(PhonemeId id) const { return matches(decode(id)); }

  static FeatureMatcher anyVowel() {
    FeatureMatcher m;
    m.type = SegType::Vowel;
    return m;
  }
  static FeatureMatcher anyConsonant() {
    FeatureMatcher m;
    m.type = SegType::Consonant;
    return m;
  }
  static FeatureMatcher frontVowel() {
    FeatureMatcher m;
    m.type = SegType::Vowel;
    m.backness = Backness::Front;
    return m;
  }
};

// Overwrite-if-set delta used by transformations ("become voiced", "place ->
// postalveolar, manner -> affricate", ...).
struct FeatureDelta {
  std::optional<SegType> type;
  std::optional<Place> place;
  std::optional<Manner> manner;
  std::optional<bool> voiced;
  std::optional<bool> aspirated;
  std::optional<bool> nasal;
  std::optional<Height> height;
  std::optional<Backness> backness;
  std::optional<bool> rounded;
  std::optional<bool> isLong;

  Features apply(Features f) const {
    if (type) f.type = *type;
    if (place) f.place = *place;
    if (manner) f.manner = *manner;
    if (voiced) f.voiced = *voiced;
    if (aspirated) f.aspirated = *aspirated;
    if (nasal) f.nasal = *nasal;
    if (height) f.height = *height;
    if (backness) f.backness = *backness;
    if (rounded) f.rounded = *rounded;
    if (isLong) f.isLong = *isLong;
    return f;
  }
};

}  // namespace lang
