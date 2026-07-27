#pragma once

#include <cstdint>
#include <vector>

namespace lang {

// Compact integer identifiers (PRD 8: avoid repeated Unicode string processing).
using PhonemeId = std::uint16_t;   // packed feature bundle, see Features.h
using MeaningId = std::uint32_t;   // stable concept id; survives word replacement
using RuleId = std::uint32_t;
using LanguageId = std::uint32_t;
using EventId = std::uint32_t;
using Generation = std::uint32_t;

inline constexpr PhonemeId kInvalidPhoneme = 0xFFFF;
inline constexpr RuleId kNoRule = 0xFFFFFFFF;
inline constexpr EventId kNoEvent = 0xFFFFFFFF;
inline constexpr LanguageId kNoLanguage = 0xFFFFFFFF;

// Language of the human-readable descriptions BAKED into a simulation
// (rule descriptions, event texts, grammar explanations). Part of the
// configuration: results are deterministic per language setting.
enum class DescLang : std::uint8_t { English = 0, Japanese = 1 };

// Well-known ids in the language-independent concept inventory (translation
// PRD 9). Content concepts use 1..89; ids from 90 up are grammatical-marker
// lexemes that evolve phonologically like any word: the translator realizes
// tense/number/negation/questions with their CURRENT historical forms.
namespace concepts {
// Grammatical markers occupy 90..99; everything from 100 up is ordinary
// conversational vocabulary (see CoreVocabulary.h).
inline constexpr MeaningId kFirstMarker = 90;
inline constexpr MeaningId kLastMarker = 99;
inline constexpr MeaningId kPastMarker = 90;
inline constexpr MeaningId kPluralMarker = 91;
inline constexpr MeaningId kNegationMarker = 92;
inline constexpr MeaningId kQuestionMarker = 93;
inline constexpr MeaningId kDefiniteArticle = 96;   // languages born with one
inline constexpr MeaningId kIndefiniteArticle = 97;

inline constexpr bool isMarker(MeaningId m) {
  return m >= kFirstMarker && m <= kLastMarker;
}
}  // namespace concepts

// A word is a sequence of phoneme ids.
using PhonemicForm = std::vector<PhonemeId>;

}  // namespace lang
