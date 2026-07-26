#include "lang/RuleLibrary.h"

#include <algorithm>

#include "lang/Phonemes.h"

namespace lang {
namespace {

std::vector<PhonemeId> filter(const std::vector<PhonemeId>& inv,
                              const FeatureMatcher& m) {
  std::vector<PhonemeId> out;
  for (PhonemeId id : inv)
    if (m.matches(id)) out.push_back(id);
  return out;
}

bool anyMatch(const std::vector<PhonemeId>& inv, const FeatureMatcher& m) {
  return std::any_of(inv.begin(), inv.end(),
                     [&](PhonemeId id) { return m.matches(id); });
}

FeatureMatcher voicelessStops() {
  FeatureMatcher m = FeatureMatcher::anyConsonant();
  m.manner = Manner::Stop;
  m.voiced = false;
  return m;
}

// Raise/lower on the classic five-level ladder so single shifts look like
// textbook chains (e -> i, o -> u) rather than micro-steps.
Height raiseClassic(Height h) {
  switch (h) {
    case Height::Open:
    case Height::NearOpen: return Height::OpenMid;
    case Height::OpenMid:
    case Height::Mid: return Height::CloseMid;
    case Height::CloseMid:
    case Height::NearClose: return Height::Close;
    default: return h;
  }
}

Height lowerClassic(Height h) {
  switch (h) {
    case Height::Close:
    case Height::NearClose: return Height::CloseMid;
    case Height::CloseMid:
    case Height::Mid: return Height::OpenMid;
    case Height::OpenMid:
    case Height::NearOpen: return Height::Open;
    default: return h;
  }
}

std::string exampleFor(const SoundChangeRule& rule,
                       const std::vector<PhonemeId>& inv) {
  // Show "x -> y" for the first affected phoneme, presentation only.
  for (PhonemeId id : inv) {
    if (!rule.target.matches(id)) continue;
    if (rule.transform.kind == Transformation::Kind::SetFeatures) {
      PhonemeId out = encode(rule.transform.set.apply(decode(id)));
      if (out != id)
        return " (" + ipaSymbol(id) + " -> " + ipaSymbol(out) + ")";
      continue;
    }
    if (rule.transform.kind == Transformation::Kind::DeleteSegment)
      return " (" + ipaSymbol(id) + " -> 0)";
    break;
  }
  return "";
}

}  // namespace

const char* categoryName(SCCategory c, DescLang lang) {
  if (lang == DescLang::Japanese) {
    switch (c) {
      case SCCategory::Lenition: return "弱化";
      case SCCategory::Fortition: return "強化";
      case SCCategory::Palatalization: return "口蓋化";
      case SCCategory::Assimilation: return "同化";
      case SCCategory::FinalDeletion: return "語末削除";
      case SCCategory::VowelRaising: return "母音上昇";
      case SCCategory::VowelLowering: return "母音下降";
      case SCCategory::VowelFronting: return "母音前舌化";
      case SCCategory::VowelReduction: return "母音弱化";
      case SCCategory::Epenthesis: return "音挿入";
      case SCCategory::Metathesis: return "音位転換";
      case SCCategory::Nasalization: return "鼻音化";
    }
    return "?";
  }
  switch (c) {
    case SCCategory::Lenition: return "lenition";
    case SCCategory::Fortition: return "fortition";
    case SCCategory::Palatalization: return "palatalization";
    case SCCategory::Assimilation: return "assimilation";
    case SCCategory::FinalDeletion: return "final deletion";
    case SCCategory::VowelRaising: return "vowel raising";
    case SCCategory::VowelLowering: return "vowel lowering";
    case SCCategory::VowelFronting: return "vowel fronting";
    case SCCategory::VowelReduction: return "vowel reduction";
    case SCCategory::Epenthesis: return "epenthesis";
    case SCCategory::Metathesis: return "metathesis";
    case SCCategory::Nasalization: return "nasalization";
  }
  return "?";
}

std::optional<SCCategory> RuleLibrary::sampleCategory(
    const SimulationConfig& config, Rng& rng) const {
  // Historically-informed plausibility weights (PRD 4.1): reductive and
  // assimilatory changes are common; metathesis and fortition are rarer.
  static constexpr double kWeights[kNumCategories] = {
      3.0,  // Lenition
      0.6,  // Fortition
      2.0,  // Palatalization
      2.0,  // Assimilation
      2.5,  // FinalDeletion
      1.2,  // VowelRaising
      1.2,  // VowelLowering
      0.9,  // VowelFronting
      2.0,  // VowelReduction
      0.8,  // Epenthesis
      0.4,  // Metathesis
      1.0,  // Nasalization
  };
  double total = 0.0;
  for (std::size_t i = 0; i < kNumCategories; ++i)
    if (config.categoryEnabled[i]) total += kWeights[i];
  if (total <= 0.0) return std::nullopt;
  double x = rng.unit() * total;
  for (std::size_t i = 0; i < kNumCategories; ++i) {
    if (!config.categoryEnabled[i]) continue;
    x -= kWeights[i];
    if (x < 0.0) return static_cast<SCCategory>(i);
  }
  return static_cast<SCCategory>(kNumCategories - 1);
}

std::optional<SoundChangeRule> RuleLibrary::instantiate(
    SCCategory category, const std::vector<PhonemeId>& inv, Rng& rng,
    DescLang lang) const {
  const bool ja = lang == DescLang::Japanese;
  SoundChangeRule rule;
  rule.category = category;

  switch (category) {
    case SCCategory::Lenition: {
      // Voiceless stop -> voiced stop or voiced fricative, between vowels.
      if (!anyMatch(inv, voicelessStops())) return std::nullopt;
      rule.target = voicelessStops();
      rule.env = Environment::intervocalic();
      rule.transform.kind = Transformation::Kind::SetFeatures;
      rule.transform.set.voiced = true;
      bool spirantize = rng.chance(0.5);
      if (spirantize) rule.transform.set.manner = Manner::Fricative;
      rule.description =
          ja ? std::string("弱化: 母音間で無声閉鎖音が有声") +
                   (spirantize ? "摩擦音" : "閉鎖音") + "になる"
             : std::string("Lenition: voiceless stops become voiced ") +
                   (spirantize ? "fricatives" : "stops") + " between vowels";
      break;
    }
    case SCCategory::Fortition: {
      // A specific voiced fricative/approximant hardens to a stop
      // word-initially (v -> b, j -> Palatal stop, w -> g).
      std::vector<PhonemeId> candidates;
      for (PhonemeId id : inv) {
        Features f = decode(id);
        if (f.type == SegType::Consonant && f.voiced &&
            (f.manner == Manner::Fricative ||
             f.manner == Manner::Approximant)) {
          candidates.push_back(id);
        }
      }
      if (candidates.empty()) return std::nullopt;
      Features chosen = decode(candidates[rng.below(
          static_cast<std::uint32_t>(candidates.size()))]);
      rule.target.type = SegType::Consonant;
      rule.target.place = chosen.place;
      rule.target.manner = chosen.manner;
      rule.target.voiced = true;
      rule.env = Environment::wordInitial();
      rule.transform.kind = Transformation::Kind::SetFeatures;
      rule.transform.set.manner = Manner::Stop;
      // Places without a plain stop counterpart shift to the nearest one
      // (v -> b, not an unpronounceable labiodental stop).
      if (chosen.place == Place::Labiodental)
        rule.transform.set.place = Place::Bilabial;
      rule.description =
          ja ? "強化: 語頭で" + describeMatcher(rule.target, lang) +
                   "が閉鎖音になる"
             : "Fortition: " + describeMatcher(rule.target) +
                   " become stops word-initially";
      break;
    }
    case SCCategory::Palatalization: {
      // Velar (or alveolar) stop -> postalveolar affricate before front
      // vowels (the PRD's flagship generalized change).
      FeatureMatcher m = FeatureMatcher::anyConsonant();
      m.manner = Manner::Stop;
      m.place = rng.chance(0.7) ? Place::Velar : Place::Alveolar;
      if (!anyMatch(inv, m)) {
        m.place = m.place == Place::Velar ? Place::Alveolar : Place::Velar;
        if (!anyMatch(inv, m)) return std::nullopt;
      }
      if (!anyMatch(inv, FeatureMatcher::frontVowel())) return std::nullopt;
      rule.target = m;
      rule.env = Environment::beforeSegment(FeatureMatcher::frontVowel());
      rule.transform.kind = Transformation::Kind::SetFeatures;
      rule.transform.set.place = Place::Postalveolar;
      rule.transform.set.manner = Manner::Affricate;
      rule.description =
          ja ? std::string("口蓋化: 前舌母音の前で") +
                   (*m.place == Place::Velar ? "軟口蓋" : "歯茎") +
                   "閉鎖音が後部歯茎破擦音になる"
             : "Palatalization: " +
                   std::string(*m.place == Place::Velar ? "velar"
                                                        : "alveolar") +
                   " stops become postalveolar affricates before front "
                   "vowels";
      break;
    }
    case SCCategory::Assimilation: {
      // Nasal place assimilation before stops (np -> mp).
      FeatureMatcher nasal = FeatureMatcher::anyConsonant();
      nasal.manner = Manner::Nasal;
      if (!anyMatch(inv, nasal)) return std::nullopt;
      FeatureMatcher stop = FeatureMatcher::anyConsonant();
      stop.manner = Manner::Stop;
      if (!anyMatch(inv, stop)) return std::nullopt;
      rule.target = nasal;
      rule.env = Environment::beforeSegment(stop);
      rule.transform.kind = Transformation::Kind::CopyFromNeighbor;
      rule.transform.copyFromLeft = false;
      rule.transform.copyPlace = true;
      rule.description =
          ja ? "同化: 鼻音が後続する閉鎖音の調音点に同化する"
             : "Assimilation: nasals take the place of a following stop";
      break;
    }
    case SCCategory::FinalDeletion: {
      // Final vowel deletion (unstressed) or final consonant deletion.
      bool vowel = rng.chance(0.6);
      if (vowel) {
        rule.target = FeatureMatcher::anyVowel();
        rule.position = PositionReq::NonInitialVowel;
        rule.description = ja ? "語末の強勢のない母音が脱落する"
                              : "Final unstressed vowels are deleted";
      } else {
        FeatureMatcher m = FeatureMatcher::anyConsonant();
        m.manner = rng.chance(0.5) ? Manner::Stop : Manner::Fricative;
        if (!anyMatch(inv, m)) return std::nullopt;
        rule.target = m;
        rule.description =
            ja ? std::string("語末の") +
                     (m.manner == Manner::Stop ? "閉鎖音" : "摩擦音") +
                     "が脱落する"
               : "Final " +
                     std::string(m.manner == Manner::Stop ? "stops"
                                                          : "fricatives") +
                     " are deleted";
      }
      rule.env = Environment::wordFinal();
      rule.transform.kind = Transformation::Kind::DeleteSegment;
      break;
    }
    case SCCategory::VowelRaising: {
      // One non-close vowel quality raises (e -> i style).
      FeatureMatcher any = FeatureMatcher::anyVowel();
      std::vector<PhonemeId> vowels = filter(inv, any);
      std::vector<PhonemeId> candidates;
      for (PhonemeId v : vowels)
        if (decode(v).height != Height::Close) candidates.push_back(v);
      if (candidates.empty()) return std::nullopt;
      Features chosen = decode(candidates[rng.below(
          static_cast<std::uint32_t>(candidates.size()))]);
      rule.target.type = SegType::Vowel;
      rule.target.height = chosen.height;
      rule.target.backness = chosen.backness;
      rule.transform.kind = Transformation::Kind::SetFeatures;
      rule.transform.set.height = raiseClassic(chosen.height);
      rule.description =
          ja ? "母音上昇: " + describeMatcher(rule.target, lang) + "が上昇する"
             : "Vowel raising: " + describeMatcher(rule.target) +
                   " are raised";
      break;
    }
    case SCCategory::VowelLowering: {
      FeatureMatcher any = FeatureMatcher::anyVowel();
      std::vector<PhonemeId> vowels = filter(inv, any);
      std::vector<PhonemeId> candidates;
      for (PhonemeId v : vowels)
        if (decode(v).height != Height::Open) candidates.push_back(v);
      if (candidates.empty()) return std::nullopt;
      Features chosen = decode(candidates[rng.below(
          static_cast<std::uint32_t>(candidates.size()))]);
      rule.target.type = SegType::Vowel;
      rule.target.height = chosen.height;
      rule.target.backness = chosen.backness;
      rule.transform.kind = Transformation::Kind::SetFeatures;
      rule.transform.set.height = lowerClassic(chosen.height);
      rule.description =
          ja ? "母音下降: " + describeMatcher(rule.target, lang) + "が下降する"
             : "Vowel lowering: " + describeMatcher(rule.target) +
                   " are lowered";
      break;
    }
    case SCCategory::VowelFronting: {
      // Back vowel -> front, keeping rounding (u -> y).
      FeatureMatcher m = FeatureMatcher::anyVowel();
      m.backness = Backness::Back;
      if (!anyMatch(inv, m)) return std::nullopt;
      rule.target = m;
      rule.transform.kind = Transformation::Kind::SetFeatures;
      rule.transform.set.backness = Backness::Front;
      rule.description = ja ? "母音前舌化: 後舌母音が前舌化する"
                            : "Vowel fronting: back vowels are fronted";
      break;
    }
    case SCCategory::VowelReduction: {
      // Unstressed (non-initial) vowels -> schwa.
      rule.target = FeatureMatcher::anyVowel();
      rule.position = PositionReq::NonInitialVowel;
      rule.transform.kind = Transformation::Kind::SetFeatures;
      rule.transform.set.height = Height::Mid;
      rule.transform.set.backness = Backness::Central;
      rule.transform.set.rounded = false;
      rule.transform.set.isLong = false;
      rule.description =
          ja ? "母音弱化: 強勢のない母音が曖昧母音(シュワー)になる"
             : "Vowel reduction: unstressed vowels become schwa";
      break;
    }
    case SCCategory::Epenthesis: {
      // Insert a vowel inside consonant clusters (CC -> CVC).
      FeatureMatcher c = FeatureMatcher::anyConsonant();
      rule.target = c;
      rule.env = Environment::beforeSegment(c);
      rule.transform.kind = Transformation::Kind::Insert;
      Features epenthetic;
      epenthetic.type = SegType::Vowel;
      if (rng.chance(0.5)) {
        epenthetic.height = Height::Mid;
        epenthetic.backness = Backness::Central;  // schwa
      } else {
        epenthetic.height = Height::CloseMid;
        epenthetic.backness = Backness::Front;  // e
      }
      rule.transform.inserted = epenthetic;
      rule.transform.insertAfter = true;
      rule.description =
          ja ? "音挿入: 子音連続の間に " + ipaSymbol(epenthetic) +
                   " が挿入される"
             : "Epenthesis: " + ipaSymbol(epenthetic) +
                   " is inserted inside consonant clusters";
      break;
    }
    case SCCategory::Metathesis: {
      // Liquid after a vowel swaps leftward (CVr -> CrV).
      FeatureMatcher liquid = FeatureMatcher::anyConsonant();
      liquid.manner = rng.chance(0.5) ? Manner::Trill : Manner::Lateral;
      if (!anyMatch(inv, liquid)) {
        liquid.manner = liquid.manner == Manner::Trill ? Manner::Lateral
                                                       : Manner::Trill;
        if (!anyMatch(inv, liquid)) return std::nullopt;
      }
      rule.target = liquid;
      rule.env = Environment::afterSegment(FeatureMatcher::anyVowel());
      rule.transform.kind = Transformation::Kind::Metathesize;
      rule.description =
          ja ? "音位転換: 流音が直前の母音と入れ替わる"
             : "Metathesis: liquids swap with a preceding vowel";
      break;
    }
    case SCCategory::Nasalization: {
      // Vowels nasalize before nasal consonants.
      FeatureMatcher nasal = FeatureMatcher::anyConsonant();
      nasal.manner = Manner::Nasal;
      if (!anyMatch(inv, nasal)) return std::nullopt;
      rule.target = FeatureMatcher::anyVowel();
      rule.target.nasal = false;
      rule.env = Environment::beforeSegment(nasal);
      rule.transform.kind = Transformation::Kind::SetFeatures;
      rule.transform.set.nasal = true;
      rule.description =
          ja ? "鼻音化: 鼻音の前で母音が鼻母音化する"
             : "Nasalization: vowels nasalize before nasals";
      break;
    }
  }

  // Sample the diffusion profile (PRD 10).
  rule.diffusion.initialAdoption = static_cast<float>(rng.range(0.02, 0.12));
  rule.diffusion.spreadRate = static_cast<float>(rng.range(0.08, 0.30));
  rule.diffusion.maxAdoption =
      rng.chance(0.8) ? 1.0f : static_cast<float>(rng.range(0.70, 0.97));
  rule.probability = 1.0f;

  rule.description += exampleFor(rule, inv);
  return rule;
}

}  // namespace lang
