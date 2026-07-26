#pragma once

#include "lang/LanguageModel.h"

namespace lang {

// The PRD's bundled demo language: Proto-X with the phoneme inventory
// /p b t d k g/ /f s/ /m n/ /r l/ (+ glides w j) /a e i o u/ (PRD 24),
// vocabulary including pater/kenti/newa/watar (PRD 2, 21), SOV word order,
// six cases across two declension classes, three genders, no articles.
// Includes the grammaticalization sources (demonstrative, "one", "go").
Language buildProtoX();

}  // namespace lang
