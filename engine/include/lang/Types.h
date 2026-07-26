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

// A word is a sequence of phoneme ids.
using PhonemicForm = std::vector<PhonemeId>;

}  // namespace lang
