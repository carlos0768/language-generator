#pragma once

#include <string>
#include <vector>

#include "lang/Events.h"
#include "lang/LanguageModel.h"
#include "lang/Rule.h"
#include "lang/SimulationConfig.h"

namespace lang {

// Full simulation output: the language tree with per-node histories, the
// instantiated rules, and the global event log. All UI/CLI queries run
// against this structure (PRD 28: what changed, when, why, which words,
// which descendants inherited it).
struct SimulationResult {
  SimulationConfig config;
  Language source;
  std::vector<LanguageNode> nodes;   // index == LanguageId; nodes[0] is root
  std::vector<SoundChangeRule> rules;   // index == RuleId
  std::vector<EvolutionEvent> events;   // index == EventId, grouped by
                                        // language (sort by .generation for a
                                        // chronological timeline)

  const LanguageNode* node(LanguageId id) const {
    return id < nodes.size() ? &nodes[id] : nullptr;
  }

  // Form of `meaning` in language `lang` at generation `gen` (walks the
  // parent chain for generations before the node's birth). Empty form if the
  // word does not exist.
  PhonemicForm formAt(LanguageId lang, MeaningId meaning, Generation gen) const;

  // Grammar of `lang` at `gen`.
  const Grammar* grammarAt(LanguageId lang, Generation gen) const;
  const GrammarSnapshot* grammarSnapshotAt(LanguageId lang,
                                           Generation gen) const;

  // Active phoneme inventory of `lang` at `gen`.
  std::vector<PhonemeId> inventoryAt(LanguageId lang, Generation gen) const;

  // Complete derivation chain of a word from the root language down to
  // `lang` (PRD 22), oldest first.
  std::vector<DerivationStep> derivationChain(LanguageId lang,
                                              MeaningId meaning) const;

  // Languages alive at `gen` (born, and not yet split).
  std::vector<LanguageId> languagesAt(Generation gen) const;

  // Events of one language including inherited (ancestor) events, ascending.
  std::vector<EventId> eventsFor(LanguageId lang) const;
};

}  // namespace lang
