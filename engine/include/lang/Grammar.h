#pragma once

#include <array>
#include <string>
#include <vector>

#include "lang/Types.h"

namespace lang {

// PRD 11: grammar is a structured model, not text.

enum class WordOrder : std::uint8_t { SOV, SVO, VSO, VOS, OVS, OSV };

enum class GCase : std::uint8_t {
  Nominative = 0,
  Accusative,
  Genitive,
  Dative,
  Ablative,
  Locative,
  Instrumental,
  Vocative,
};
inline constexpr std::size_t kMaxCases = 8;

// Case endings are PhonemicForms so they erode under the same sound-change
// engine as ordinary words — the mechanism that couples phonological and
// grammatical change (PRD 13). An empty form is a zero ending (possible and
// meaningful after erosion).
struct Paradigm {
  std::uint16_t declensionClass = 0;
  std::array<PhonemicForm, kMaxCases> endings{};  // indexed by GCase

  bool operator==(const Paradigm&) const = default;
};

struct CaseSystem {
  std::vector<GCase> cases;        // active cases, ascending order
  std::vector<Paradigm> paradigms; // sorted by declensionClass

  bool hasCase(GCase c) const {
    for (GCase g : cases)
      if (g == c) return true;
    return false;
  }

  bool operator==(const CaseSystem&) const = default;
};

enum class TenseSystem : std::uint8_t { None, PresentPast, PresentPastFuture };

enum class ArticleSystem : std::uint8_t {
  None,
  DefiniteOnly,
  IndefiniteOnly,
  Both,
};

struct Grammar {
  WordOrder wordOrder = WordOrder::SOV;
  CaseSystem caseSystem;
  TenseSystem tenseSystem = TenseSystem::PresentPast;
  ArticleSystem articleSystem = ArticleSystem::None;
  std::uint8_t grammaticalGenders = 0;  // 0 = no gender system
  bool subjectAgreement = false;
  bool objectAgreement = false;

  bool operator==(const Grammar&) const = default;
};

const char* wordOrderName(WordOrder w);  // universal acronyms (SOV, SVO, ...)
const char* caseName(GCase c, DescLang lang = DescLang::English);
const char* tenseSystemName(TenseSystem t, DescLang lang = DescLang::English);
const char* articleSystemName(ArticleSystem a,
                              DescLang lang = DescLang::English);

}  // namespace lang
