#pragma once

#include "lang/LanguageModel.h"

namespace lang {

// Additional bundled source languages beyond Proto-X (ProtoX.h). The engine
// is language-agnostic; these builders only supply data: phonemes (as
// feature bundles via IPA), vocabulary, grammar, and grammaticalization
// chains. Meaning ids match Proto-X for shared concepts.

// Modern Japanese: SOV; the case particles (ga, o, no, ni, de, kara) are
// modeled as agglutinative case endings on one declension class, so they
// erode and merge under sound change like any suffix. No articles, no
// gender. Glosses are Japanese. Chains: demonstrative sore -> definite
// article, hitotsu -> indefinite article, iku -> future marker.
Language buildJapanese();

// Modern English: SVO; the case system is the residual noun case (zero
// nominative vs. genitive -s) — eroding it to nothing reproduces "no
// productive case system". Definite + indefinite articles already exist;
// tense starts present/past so the "going to" chain can innovate a future
// marker. Glosses are English.
Language buildEnglish();

}  // namespace lang
