#pragma once

#include <vector>

#include "lang/Rule.h"
#include "lang/Types.h"

namespace lang {

// Indices in `form` where the rule's target+environment+position match.
// Matching is evaluated against the input form only; call applyRule to apply
// all sites as a simultaneous batch (Neogrammarian regularity — a rule never
// feeds itself within one application).
std::vector<std::size_t> matchSites(const PhonemicForm& form,
                                    const SoundChangeRule& rule,
                                    bool isSuffix = false);

struct RuleApplication {
  PhonemicForm result;
  bool changed = false;
};

// Applies the rule to every matching site simultaneously. `isSuffix` treats
// the form as a bound suffix (case ending): the left edge is not a word
// boundary but a generic stem-final vowel, while the right edge is still
// word-final. Used to erode paradigm endings with the same rules as words.
RuleApplication applyRule(const PhonemicForm& form, const SoundChangeRule& rule,
                          bool isSuffix = false);

}  // namespace lang
