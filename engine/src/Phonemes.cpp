#include "lang/Phonemes.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace lang {
namespace {

const char* consonantBase(Place p, Manner m, bool voiced) {
  switch (p) {
    case Place::Bilabial:
      switch (m) {
        case Manner::Stop: return voiced ? "b" : "p";
        case Manner::Nasal: return "m";
        case Manner::Trill: return "ʙ";           // ʙ
        case Manner::Fricative: return voiced ? "β" : "ɸ";  // β ɸ
        default: return nullptr;
      }
    case Place::Labiodental:
      switch (m) {
        case Manner::Fricative: return voiced ? "v" : "f";
        case Manner::Nasal: return "ɱ";           // ɱ
        case Manner::Approximant: return "ʋ";     // ʋ
        default: return nullptr;
      }
    case Place::Dental:
      switch (m) {
        case Manner::Fricative: return voiced ? "ð" : "θ";  // ð θ
        case Manner::Stop: return voiced ? "d̪" : "t̪";     // d̪ t̪
        default: return nullptr;
      }
    case Place::Alveolar:
      switch (m) {
        case Manner::Stop: return voiced ? "d" : "t";
        case Manner::Affricate: return voiced ? "dz" : "ts";
        case Manner::Fricative: return voiced ? "z" : "s";
        case Manner::Nasal: return "n";
        case Manner::Trill: return "r";
        case Manner::Tap: return "ɾ";             // ɾ
        case Manner::Lateral: return "l";
        case Manner::Approximant: return "ɹ";     // ɹ
        default: return nullptr;
      }
    case Place::Postalveolar:
      switch (m) {
        case Manner::Affricate: return voiced ? "dʒ" : "tʃ";  // dʒ tʃ
        case Manner::Fricative: return voiced ? "ʒ" : "ʃ";    // ʒ ʃ
        default: return nullptr;
      }
    case Place::Palatal:
      switch (m) {
        case Manner::Stop: return voiced ? "ɟ" : "c";              // ɟ
        case Manner::Fricative: return voiced ? "ʝ" : "ç";    // ʝ ç
        case Manner::Nasal: return "ɲ";           // ɲ
        case Manner::Approximant: return "j";
        case Manner::Lateral: return "ʎ";         // ʎ
        default: return nullptr;
      }
    case Place::Velar:
      switch (m) {
        case Manner::Stop: return voiced ? "g" : "k";
        case Manner::Fricative: return voiced ? "ɣ" : "x";         // ɣ
        case Manner::Nasal: return "ŋ";           // ŋ
        // Pragmatic mapping: the voiced velar approximant displays as /w/
        // (labiovelar glide), its voiceless partner as /ʍ/.
        case Manner::Approximant: return voiced ? "w" : "ʍ";
        default: return nullptr;
      }
    case Place::Uvular:
      switch (m) {
        case Manner::Stop: return voiced ? "ɢ" : "q";              // ɢ
        case Manner::Fricative: return voiced ? "ʁ" : "χ";    // ʁ χ
        case Manner::Trill: return "ʀ";           // ʀ
        case Manner::Nasal: return "ɴ";           // ɴ
        default: return nullptr;
      }
    case Place::Glottal:
      switch (m) {
        case Manner::Stop: return "ʔ";            // ʔ
        case Manner::Fricative: return voiced ? "ɦ" : "h";         // ɦ
        default: return nullptr;
      }
    default:
      return nullptr;
  }
}

const char* vowelBase(Height h, Backness b, bool rounded) {
  switch (h) {
    case Height::Close:
      if (b == Backness::Front) return rounded ? "y" : "i";
      if (b == Backness::Central) return rounded ? "ʉ" : "ɨ";  // ʉ ɨ
      if (b == Backness::Back) return rounded ? "u" : "ɯ";          // ɯ
      break;
    case Height::NearClose:
      if (b == Backness::Front) return rounded ? "ʏ" : "ɪ";    // ʏ ɪ
      if (b == Backness::Back && rounded) return "ʊ";               // ʊ
      break;
    case Height::CloseMid:
      if (b == Backness::Front) return rounded ? "ø" : "e";         // ø
      if (b == Backness::Central) return rounded ? "ɵ" : "ɘ";  // ɵ ɘ
      if (b == Backness::Back) return rounded ? "o" : "ɤ";          // ɤ
      break;
    case Height::Mid:
      if (b == Backness::Front) return rounded ? "ø̞" : "e̞";  // ø̞ e̞
      if (b == Backness::Central && !rounded) return "ə";           // ə
      if (b == Backness::Back) return rounded ? "o̞" : "ɤ̞";
      break;
    case Height::OpenMid:
      if (b == Backness::Front) return rounded ? "œ" : "ɛ";    // œ ɛ
      if (b == Backness::Central) return rounded ? "ɞ" : "ɜ";  // ɞ ɜ
      if (b == Backness::Back) return rounded ? "ɔ" : "ʌ";     // ɔ ʌ
      break;
    case Height::NearOpen:
      if (b == Backness::Front && !rounded) return "æ";             // æ
      if (b == Backness::Central && !rounded) return "ɐ";           // ɐ
      break;
    case Height::Open:
      if (b == Backness::Front) return rounded ? "ɶ" : "a";         // ɶ
      if (b == Backness::Central && !rounded) return "ä";           // ä
      if (b == Backness::Back) return rounded ? "ɒ" : "ɑ";     // ɒ ɑ
      break;
    default:
      break;
  }
  return nullptr;
}

// All feature bundles the symbol tables cover, used to build the reverse map.
std::vector<Features> enumerateKnownFeatures() {
  std::vector<Features> out;
  for (int p = 1; p <= static_cast<int>(Place::Glottal); ++p) {
    for (int m = 1; m <= static_cast<int>(Manner::Approximant); ++m) {
      for (int voiced = 0; voiced < 2; ++voiced) {
        for (int asp = 0; asp < 2; ++asp) {
          Features f;
          f.type = SegType::Consonant;
          f.place = static_cast<Place>(p);
          f.manner = static_cast<Manner>(m);
          f.voiced = voiced;
          f.aspirated = asp;
          out.push_back(f);
        }
      }
    }
  }
  for (int h = 1; h <= static_cast<int>(Height::Open); ++h) {
    for (int b = 1; b <= static_cast<int>(Backness::Back); ++b) {
      for (int r = 0; r < 2; ++r) {
        for (int lng = 0; lng < 2; ++lng) {
          for (int nas = 0; nas < 2; ++nas) {
            Features f;
            f.type = SegType::Vowel;
            f.height = static_cast<Height>(h);
            f.backness = static_cast<Backness>(b);
            f.rounded = r;
            f.isLong = lng;
            f.nasal = nas;
            out.push_back(f);
          }
        }
      }
    }
  }
  return out;
}

bool hasFallbackSymbol(const std::string& s) { return !s.empty() && s[0] == '['; }

const std::map<std::string, Features>& reverseMap() {
  static const std::map<std::string, Features> map = [] {
    std::map<std::string, Features> m;
    for (const Features& f : enumerateKnownFeatures()) {
      std::string sym = ipaSymbol(f);
      if (!hasFallbackSymbol(sym)) m.emplace(sym, f);
    }
    // Common alias: IPA prefers U+0261 for the voiced velar stop.
    Features g;
    g.type = SegType::Consonant;
    g.place = Place::Velar;
    g.manner = Manner::Stop;
    g.voiced = true;
    m.emplace("ɡ", g);
    return m;
  }();
  return map;
}

const char* placeNameJa(Place p) {
  switch (p) {
    case Place::Bilabial: return "両唇";
    case Place::Labiodental: return "唇歯";
    case Place::Dental: return "歯";
    case Place::Alveolar: return "歯茎";
    case Place::Postalveolar: return "後部歯茎";
    case Place::Palatal: return "硬口蓋";
    case Place::Velar: return "軟口蓋";
    case Place::Uvular: return "口蓋垂";
    case Place::Glottal: return "声門";
    default: return "";
  }
}

const char* mannerNameJa(Manner m) {
  switch (m) {
    case Manner::Stop: return "閉鎖音";
    case Manner::Affricate: return "破擦音";
    case Manner::Fricative: return "摩擦音";
    case Manner::Nasal: return "鼻音";
    case Manner::Trill: return "ふるえ音";
    case Manner::Tap: return "はじき音";
    case Manner::Lateral: return "側面音";
    case Manner::Approximant: return "接近音";
    default: return "";
  }
}

const char* heightNameJa(Height h) {
  switch (h) {
    case Height::Close: return "狭";
    case Height::NearClose: return "準狭";
    case Height::CloseMid: return "半狭";
    case Height::Mid: return "中央";
    case Height::OpenMid: return "半広";
    case Height::NearOpen: return "準広";
    case Height::Open: return "広";
    default: return "";
  }
}

const char* backnessNameJa(Backness b) {
  switch (b) {
    case Backness::Front: return "前舌";
    case Backness::Central: return "中舌";
    case Backness::Back: return "後舌";
    default: return "";
  }
}

const char* placeName(Place p) {
  switch (p) {
    case Place::Bilabial: return "bilabial";
    case Place::Labiodental: return "labiodental";
    case Place::Dental: return "dental";
    case Place::Alveolar: return "alveolar";
    case Place::Postalveolar: return "postalveolar";
    case Place::Palatal: return "palatal";
    case Place::Velar: return "velar";
    case Place::Uvular: return "uvular";
    case Place::Glottal: return "glottal";
    default: return "";
  }
}

const char* mannerName(Manner m) {
  switch (m) {
    case Manner::Stop: return "stop";
    case Manner::Affricate: return "affricate";
    case Manner::Fricative: return "fricative";
    case Manner::Nasal: return "nasal";
    case Manner::Trill: return "trill";
    case Manner::Tap: return "tap";
    case Manner::Lateral: return "lateral";
    case Manner::Approximant: return "approximant";
    default: return "";
  }
}

const char* heightName(Height h) {
  switch (h) {
    case Height::Close: return "close";
    case Height::NearClose: return "near-close";
    case Height::CloseMid: return "close-mid";
    case Height::Mid: return "mid";
    case Height::OpenMid: return "open-mid";
    case Height::NearOpen: return "near-open";
    case Height::Open: return "open";
    default: return "";
  }
}

const char* backnessName(Backness b) {
  switch (b) {
    case Backness::Front: return "front";
    case Backness::Central: return "central";
    case Backness::Back: return "back";
    default: return "";
  }
}

}  // namespace

std::string ipaSymbol(const Features& f) {
  if (f.type == SegType::Consonant) {
    const char* base = consonantBase(f.place, f.manner, f.voiced);
    if (!base) return "[C?]";
    std::string s = base;
    if (f.aspirated) s += "ʰ";  // ʰ
    if (f.nasal && f.manner != Manner::Nasal) s = "ⁿ" + s;  // ⁿ (prenasalized)
    return s;
  }
  const char* base = vowelBase(f.height, f.backness, f.rounded);
  if (!base) return "[V?]";
  std::string s = base;
  if (f.nasal) s += "̃";  // combining tilde
  if (f.isLong) s += "ː";  // ː
  return s;
}

std::string ipaSymbol(PhonemeId id) {
  if (id == kInvalidPhoneme) return "?";
  return ipaSymbol(decode(id));
}

std::optional<Features> featuresForSymbol(const std::string& symbol) {
  const auto& m = reverseMap();
  auto it = m.find(symbol);
  if (it == m.end()) return std::nullopt;
  return it->second;
}

std::string formToString(const PhonemicForm& form) {
  std::string out;
  for (PhonemeId id : form) out += ipaSymbol(id);
  return out;
}

std::optional<PhonemicForm> parseForm(const std::string& text) {
  const auto& m = reverseMap();
  std::size_t maxKeyLen = 0;
  for (const auto& [k, v] : m) maxKeyLen = std::max(maxKeyLen, k.size());

  PhonemicForm form;
  std::size_t i = 0;
  while (i < text.size()) {
    if (text[i] == ' ') {
      ++i;
      continue;
    }
    bool matched = false;
    std::size_t tryLen = std::min(maxKeyLen, text.size() - i);
    for (std::size_t len = tryLen; len >= 1; --len) {
      auto it = m.find(text.substr(i, len));
      if (it != m.end()) {
        form.push_back(encode(it->second));
        i += len;
        matched = true;
        break;
      }
    }
    if (!matched) return std::nullopt;
  }
  return form;
}

std::string describeFeatures(const Features& f, DescLang lang) {
  std::string s;
  if (lang == DescLang::Japanese) {
    if (f.type == SegType::Consonant) {
      if (f.nasal && f.manner != Manner::Nasal) s += "前鼻音化";
      s += f.voiced ? "有声" : "無声";
      if (f.aspirated) s += "帯気";
      s += placeNameJa(f.place);
      s += mannerNameJa(f.manner);
    } else {
      if (f.nasal) s += "鼻音化した";
      if (f.isLong) s += "長";
      s += heightNameJa(f.height);
      s += backnessNameJa(f.backness);
      if (f.rounded) s += "円唇";
      s += "母音";
    }
    return s;
  }
  if (f.type == SegType::Consonant) {
    if (f.nasal && f.manner != Manner::Nasal) s += "prenasalized ";
    s += f.voiced ? "voiced " : "voiceless ";
    if (f.aspirated) s += "aspirated ";
    s += placeName(f.place);
    s += " ";
    s += mannerName(f.manner);
  } else {
    if (f.nasal) s += "nasalized ";
    if (f.isLong) s += "long ";
    s += heightName(f.height);
    s += " ";
    s += backnessName(f.backness);
    s += f.rounded ? " rounded vowel" : " vowel";
  }
  return s;
}

std::string describeMatcher(const FeatureMatcher& m, DescLang lang) {
  std::string s;
  if (lang == DescLang::Japanese) {
    if (m.type && *m.type == SegType::Vowel) {
      if (m.nasal && *m.nasal) s += "鼻音化した";
      if (m.isLong && *m.isLong) s += "長";
      if (m.height) s += heightNameJa(*m.height);
      if (m.backness) s += backnessNameJa(*m.backness);
      if (m.rounded) s += *m.rounded ? "円唇" : "非円唇";
      s += "母音";
      return s;
    }
    if (m.type && *m.type == SegType::Consonant) {
      if (m.voiced) s += *m.voiced ? "有声" : "無声";
      if (m.aspirated && *m.aspirated) s += "帯気";
      if (m.place) s += placeNameJa(*m.place);
      s += m.manner ? mannerNameJa(*m.manner) : "子音";
      return s;
    }
    return "分節音";
  }
  if (m.type && *m.type == SegType::Vowel) {
    if (m.nasal && *m.nasal) s += "nasalized ";
    if (m.isLong && *m.isLong) s += "long ";
    if (m.height) {
      s += heightName(*m.height);
      s += " ";
    }
    if (m.backness) {
      s += backnessName(*m.backness);
      s += " ";
    }
    if (m.rounded) s += *m.rounded ? "rounded " : "unrounded ";
    s += "vowel";
    return s + "s";
  }
  if (m.type && *m.type == SegType::Consonant) {
    if (m.voiced) s += *m.voiced ? "voiced " : "voiceless ";
    if (m.aspirated && *m.aspirated) s += "aspirated ";
    if (m.place) {
      s += placeName(*m.place);
      s += " ";
    }
    if (m.manner) {
      s += mannerName(*m.manner);
      s += "s";
    } else {
      s += "consonants";
    }
    return s;
  }
  return "segments";
}

}  // namespace lang
