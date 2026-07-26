#pragma once

#include <string>
#include <vector>

#include "lang/Types.h"

namespace lang {

// PRD 19: every evolutionary change generates an event. Events are the basis
// for the UI timeline and for causal explanations (an event may reference the
// earlier events that caused it, e.g. a word-order shift caused by case
// mergers).
enum class EventType : std::uint8_t {
  SoundChange,
  WordReplacement,
  CaseLoss,
  CaseCreation,
  WordOrderShift,
  Grammaticalization,
  PhonemeCreation,
  PhonemeLoss,
  LanguageSplit,
};

const char* eventTypeName(EventType t);

struct EvolutionEvent {
  EventId id = kNoEvent;
  EventType type = EventType::SoundChange;
  Generation generation = 0;
  LanguageId language = kNoLanguage;
  RuleId rule = kNoRule;          // for SoundChange events
  std::vector<EventId> causes;    // earlier events that triggered this one
  std::string description;
};

}  // namespace lang
