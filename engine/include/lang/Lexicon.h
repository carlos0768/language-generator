#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "lang/Types.h"

namespace lang {

enum class WordClass : std::uint8_t {
  Noun,
  Verb,
  Adjective,
  Adverb,
  Pronoun,
  Determiner,
  Adposition,
  Numeral,
  Conjunction,
  Particle,
  Other,
};

// PRD 8: meaning id, lemma (gloss), phonemic form, word class, frequency,
// morphological information. Evolution history lives in the per-language
// DerivationTimeline (LanguageModel.h), not inline, so a branch only stores
// its own deltas.
struct LexicalEntry {
  MeaningId meaning = 0;
  std::string gloss;        // e.g. "father"
  PhonemicForm form;        // current form as phoneme ids
  WordClass wordClass = WordClass::Noun;
  float frequency = 0.5f;   // 0..1, drives lexical diffusion order
  std::uint16_t declensionClass = 0;
  std::uint8_t gender = 0;

  bool operator==(const LexicalEntry&) const = default;
};

// Entries are kept sorted by MeaningId: iteration order is part of the
// deterministic contract (PRD 4.2).
class Lexicon {
 public:
  void add(LexicalEntry entry) {
    auto it = std::lower_bound(
        entries_.begin(), entries_.end(), entry.meaning,
        [](const LexicalEntry& e, MeaningId m) { return e.meaning < m; });
    entries_.insert(it, std::move(entry));
  }

  const LexicalEntry* find(MeaningId meaning) const {
    auto it = std::lower_bound(
        entries_.begin(), entries_.end(), meaning,
        [](const LexicalEntry& e, MeaningId m) { return e.meaning < m; });
    if (it != entries_.end() && it->meaning == meaning) return &*it;
    return nullptr;
  }

  LexicalEntry* find(MeaningId meaning) {
    return const_cast<LexicalEntry*>(
        static_cast<const Lexicon*>(this)->find(meaning));
  }

  const std::vector<LexicalEntry>& entries() const { return entries_; }
  std::vector<LexicalEntry>& entries() { return entries_; }
  std::size_t size() const { return entries_.size(); }

  bool operator==(const Lexicon&) const = default;

 private:
  std::vector<LexicalEntry> entries_;
};

}  // namespace lang
