#pragma once

#include <utility>
#include <vector>

#include "lang/Grammar.h"

namespace lang {

// PRD 13/23: phonological erosion of case endings drives case merger/loss.
// After sound changes have applied to paradigm endings, this analysis finds
// case pairs whose endings have become indistinguishable.
struct HomophonyAnalysis {
  int activeCases = 0;
  // Average number of formally distinct endings per paradigm; when this drops
  // below activeCases the system is syncretic.
  double avgDistinctForms = 0.0;
  // Case pairs (loser, winner) with identical endings in EVERY paradigm.
  std::vector<std::pair<GCase, GCase>> fullPairs;
  // Case pairs identical in at least half of the paradigms.
  std::vector<std::pair<GCase, GCase>> partialPairs;
};

HomophonyAnalysis analyzeHomophony(const CaseSystem& cs);

// Merges `loser` into `winner`: the loser case disappears from the system and
// its paradigm cells are cleared. `winner` should be the more core case
// (lower enum value).
void mergeCase(CaseSystem& cs, GCase loser, GCase winner);

// True when the last remaining case no longer marks anything (all endings
// empty) — the case system as a whole is lost.
bool caseSystemExhausted(const CaseSystem& cs);

}  // namespace lang
