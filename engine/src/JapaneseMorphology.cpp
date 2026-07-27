#include "lang/CoreVocabulary.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace lang {
namespace {

// The last UTF-8 codepoint of a surface form is its inflecting kana, even when
// the stem is written with kanji (食べる -> る).
std::size_t lastCodepointStart(const std::string& s) {
  if (s.empty()) return 0;
  std::size_t i = s.size() - 1;
  while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
  return i;
}

std::string dropLast(const std::string& s) {
  return s.substr(0, lastCodepointStart(s));
}

std::string lastKana(const std::string& s) {
  return s.substr(lastCodepointStart(s));
}

// Godan verbs inflect by moving their final kana around its consonant row.
struct Row {
  const char* dictionary;  // う-row: the dictionary form's last kana
  const char* i;           // い-row: polite stem   (書き+ます)
  const char* a;           // あ-row: negative stem (書か+ない)
  const char* te;          // past suffix incl. any sound change (書い+た)
  const char* ta;
};

const Row* rowFor(JaInflection infl) {
  static const Row kU{"う", "い", "わ", "っ", "た"};
  static const Row kKu{"く", "き", "か", "い", "た"};
  static const Row kGu{"ぐ", "ぎ", "が", "い", "だ"};
  static const Row kSu{"す", "し", "さ", "し", "た"};
  static const Row kTsu{"つ", "ち", "た", "っ", "た"};
  static const Row kNu{"ぬ", "に", "な", "ん", "だ"};
  static const Row kBu{"ぶ", "び", "ば", "ん", "だ"};
  static const Row kMu{"む", "み", "ま", "ん", "だ"};
  static const Row kRu{"る", "り", "ら", "っ", "た"};
  static const Row kIku{"く", "き", "か", "っ", "た"};  // 行く is irregular
  switch (infl) {
    case JaInflection::GodanU: return &kU;
    case JaInflection::GodanKu: return &kKu;
    case JaInflection::GodanGu: return &kGu;
    case JaInflection::GodanSu: return &kSu;
    case JaInflection::GodanTsu: return &kTsu;
    case JaInflection::GodanNu: return &kNu;
    case JaInflection::GodanBu: return &kBu;
    case JaInflection::GodanMu: return &kMu;
    case JaInflection::GodanRu: return &kRu;
    case JaInflection::GodanIku: return &kIku;
    default: return nullptr;
  }
}

void add(std::vector<JaForm>& out, std::string surface, bool past, bool neg) {
  if (surface.empty()) return;
  for (const JaForm& f : out)
    if (f.surface == surface) return;  // first definition wins
  out.push_back({std::move(surface), past, neg});
}

}  // namespace

// Enough of the paradigm to recognize ordinary conversational input. Japanese
// morphology is far larger than this; anything outside it is what the optional
// AI analyzer is for (translation PRD 69).
std::vector<JaForm> japaneseForms(const std::string& dict, JaInflection infl) {
  std::vector<JaForm> out;
  if (dict.empty() || infl == JaInflection::None) {
    add(out, dict, false, false);
    return out;
  }

  if (const Row* row = rowFor(infl)) {
    if (lastKana(dict) != row->dictionary) {
      add(out, dict, false, false);  // irregular spelling: recognize as-is
      return out;
    }
    const std::string stem = dropLast(dict);
    const std::string polite = stem + row->i;
    const std::string neg = stem + row->a;
    const std::string past = stem + row->te + row->ta;

    add(out, dict, false, false);
    add(out, polite + "ます", false, false);
    add(out, past, true, false);
    add(out, polite + "ました", true, false);
    add(out, neg + "ない", false, true);
    add(out, polite + "ません", false, true);
    add(out, neg + "なかった", true, true);
    add(out, polite + "ませんでした", true, true);
    return out;
  }

  switch (infl) {
    case JaInflection::Ichidan: {
      if (lastKana(dict) != "る") {
        add(out, dict, false, false);
        break;
      }
      const std::string stem = dropLast(dict);
      add(out, dict, false, false);
      add(out, stem + "ます", false, false);
      add(out, stem + "た", true, false);
      add(out, stem + "ました", true, false);
      add(out, stem + "ない", false, true);
      add(out, stem + "ません", false, true);
      add(out, stem + "なかった", true, true);
      add(out, stem + "ませんでした", true, true);
      break;
    }
    case JaInflection::Kuru: {
      // 来る is suppletive; the kanji stays put while the reading changes.
      const std::string stem = dropLast(dict);  // 来
      add(out, dict, false, false);
      add(out, stem + "ます", false, false);
      add(out, stem + "た", true, false);
      add(out, stem + "ました", true, false);
      add(out, stem + "ない", false, true);
      add(out, stem + "ません", false, true);
      break;
    }
    case JaInflection::Suru: {
      // JMdict lists these under the noun (勉強), which takes する.
      add(out, dict, false, false);
      add(out, dict + "する", false, false);
      add(out, dict + "します", false, false);
      add(out, dict + "した", true, false);
      add(out, dict + "しました", true, false);
      add(out, dict + "しない", false, true);
      add(out, dict + "しません", false, true);
      add(out, dict + "しなかった", true, true);
      break;
    }
    case JaInflection::IAdj: {
      if (lastKana(dict) != "い") {
        add(out, dict, false, false);
        break;
      }
      const std::string stem = dropLast(dict);
      add(out, dict, false, false);
      add(out, stem + "かった", true, false);
      add(out, stem + "くない", false, true);
      add(out, stem + "くなかった", true, true);
      add(out, stem + "く", false, false);
      break;
    }
    case JaInflection::NaAdj: {
      add(out, dict, false, false);
      add(out, dict + "だ", false, false);
      add(out, dict + "です", false, false);
      add(out, dict + "だった", true, false);
      add(out, dict + "でした", true, false);
      add(out, dict + "じゃない", false, true);
      add(out, dict + "ではない", false, true);
      add(out, dict + "な", false, false);
      break;
    }
    default:
      add(out, dict, false, false);
      break;
  }
  return out;
}

JaInflection japaneseInflection(MeaningId conceptId) {
  static const std::unordered_map<MeaningId, JaInflection> kMap = [] {
    // Concepts 1..40 are hand written (ProtoX.cpp / SampleLanguages.cpp) and
    // carry no inflection column, so their classes live here.
    std::unordered_map<MeaningId, JaInflection> m{
        {3, JaInflection::IAdj},        // 新しい
        {7, JaInflection::GodanIku},    // 行く
        {21, JaInflection::IAdj},       // 大きい
        {22, JaInflection::IAdj},       // 小さい
        {23, JaInflection::Ichidan},    // 食べる
        {24, JaInflection::GodanMu},    // 飲む
        {25, JaInflection::Ichidan},    // 見る
        {26, JaInflection::Ichidan},    // 寝る
        {30, JaInflection::Ichidan},    // 与える
        {31, JaInflection::GodanRu},    // 取る
        {39, JaInflection::GodanRu},    // 知る
        {40, JaInflection::Kuru},       // 来る
    };
    for (const ConceptRow& c : coreVocabulary())
      if (c.inflection != JaInflection::None) m.emplace(c.id, c.inflection);
    return m;
  }();
  auto it = kMap.find(conceptId);
  return it == kMap.end() ? JaInflection::None : it->second;
}

}  // namespace lang
