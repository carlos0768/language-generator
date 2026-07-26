#pragma once

#include <optional>
#include <string>
#include <vector>

#include "lang/Events.h"
#include "lang/Grammar.h"
#include "lang/Grammaticalization.h"
#include "lang/Lexicon.h"
#include "lang/Types.h"

namespace lang {

// A language (PRD 6): phonology (implicit in the forms — the active phoneme
// inventory is the set of ids in use), vocabulary, morphology (paradigms in
// the case system + per-entry morphological info), grammar.
struct Language {
  LanguageId id = 0;
  std::string name;
  Grammar grammar;
  Lexicon lexicon;
  std::vector<GrammaticalizationChain> chains;
  Generation birthGen = 0;

  // Set of phoneme ids in use across lexicon and paradigm endings, ascending.
  std::vector<PhonemeId> activeInventory() const;
};

// One recorded change of one word. Steps are stored only when the word
// actually changes, so history is sparse in time; the full form is stored per
// step, so "form at generation G" is a binary search, not a replay.
struct DerivationStep {
  Generation gen = 0;
  RuleId rule = kNoRule;      // kNoRule for non-rule steps (initial form,
                              // replacement, grammaticalization erosion)
  PhonemicForm result;
  std::string note;           // used when rule == kNoRule

  bool operator==(const DerivationStep&) const = default;
};

struct DerivationTimeline {
  MeaningId meaning = 0;
  std::vector<DerivationStep> steps;  // ascending by gen

  // Last step at or before `gen`, or nullptr.
  const DerivationStep* stepAt(Generation gen) const;
};

// Grammar state recorded whenever it changes (sparse).
struct GrammarSnapshot {
  Generation gen = 0;
  Grammar grammar;
  std::string explanation;  // why the change happened, for the UI
};

// Active phoneme inventory recorded whenever it changes (sparse). Stores the
// cumulative set so queries need no replay.
struct InventoryDelta {
  Generation gen = 0;
  std::vector<PhonemeId> added;
  std::vector<PhonemeId> removed;
  std::vector<PhonemeId> inventory;  // full set at this generation, ascending
};

// PRD 30: a descendant language is parent + its own deltas, like version
// control. All history vectors contain only THIS node's changes; queries for
// generations before birthGen delegate to the parent chain.
struct LanguageNode {
  LanguageId id = 0;
  std::string name;
  std::optional<LanguageId> parent;
  Generation birthGen = 0;
  Generation endGen = 0;  // generation the node split or the simulation ended
  std::vector<LanguageId> children;

  std::vector<DerivationTimeline> wordTimelines;  // sorted by meaning
  std::vector<GrammarSnapshot> grammarSnapshots;  // ascending by gen
  std::vector<InventoryDelta> inventoryDeltas;    // ascending by gen
  std::vector<EventId> events;                    // this node's events

  Language finalState;  // materialized state at endGen

  bool isLeaf() const { return children.empty(); }
  const DerivationTimeline* timeline(MeaningId m) const;
};

}  // namespace lang
