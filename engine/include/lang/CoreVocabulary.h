#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lang/Lexicon.h"
#include "lang/Types.h"

namespace lang {

// How a Japanese word inflects. Needed to recognize 食べた / 食べない as forms
// of 食べる without storing every conjugation (translation PRD 57).
enum class JaInflection : std::uint8_t {
  None = 0,
  Ichidan,   // 食べる -> 食べた
  GodanU,    // 言う   -> 言った
  GodanKu,   // 書く   -> 書いた
  GodanGu,   // 泳ぐ   -> 泳いだ
  GodanSu,   // 話す   -> 話した
  GodanTsu,  // 待つ   -> 待った
  GodanNu,   // 死ぬ   -> 死んだ
  GodanBu,   // 遊ぶ   -> 遊んだ
  GodanMu,   // 飲む   -> 飲んだ
  GodanRu,   // 取る   -> 取った
  GodanIku,  // 行く   -> 行った (irregular)
  Kuru,      // 来る   -> 来た
  Suru,      // する   -> した
  IAdj,      // 大きい -> 大きかった
  NaAdj,     // 静か   -> 静かだ
};

// One concept in the shared inventory: the same meaning, written the way each
// bundled language writes it. Concept ids are stable across languages, which
// is what makes translation go through meaning rather than through words.
struct ConceptRow {
  MeaningId id = 0;
  const char* en = "";       // English surface / gloss
  const char* enIpa = "";    // English pronunciation, engine IPA
  const char* ja = "";       // Japanese surface (kanji or kana)
  const char* jaKana = "";   // Japanese reading, kana only
  WordClass wordClass = WordClass::Noun;
  JaInflection inflection = JaInflection::None;
  float frequency = 0.5f;
};

// The generated conversational vocabulary, ordered by descending frequency;
// ids start at 100 (1..40 are the hand-written PRD core, 90..97 are markers).
const std::vector<ConceptRow>& coreVocabulary();

// Conjugated / inflected surface forms of one Japanese entry, so the analyzer
// can map 食べた, 食べない, 食べません ... back onto the dictionary form.
struct JaForm {
  std::string surface;
  bool past = false;
  bool negated = false;
};
std::vector<JaForm> japaneseForms(const std::string& dictionaryForm,
                                  JaInflection inflection);

// How the concept inflects in Japanese, or None if it does not (or is one of
// the hand-written core concepts, which carry their own forms).
JaInflection japaneseInflection(MeaningId conceptId);

}  // namespace lang
