#include "doctest.h"
#include "lang/Phonemes.h"
#include "lang/ProtoX.h"
#include "lang/RuleApply.h"
#include "lang/RuleLibrary.h"

using namespace lang;

namespace {

PhonemicForm ipa(const char* s) {
  auto f = parseForm(s);
  REQUIRE(f.has_value());
  return *f;
}

SoundChangeRule lenitionRule() {
  // Voiceless stops become voiced between vowels.
  SoundChangeRule r;
  r.target = FeatureMatcher::anyConsonant();
  r.target.manner = Manner::Stop;
  r.target.voiced = false;
  r.env = Environment::intervocalic();
  r.transform.kind = Transformation::Kind::SetFeatures;
  r.transform.set.voiced = true;
  return r;
}

}  // namespace

TEST_CASE("intervocalic voicing: ata -> ada, but word edges untouched") {
  SoundChangeRule r = lenitionRule();
  CHECK(formToString(applyRule(ipa("ata"), r).result) == "ada");
  // Initial and final stops are not intervocalic.
  CHECK(formToString(applyRule(ipa("tat"), r).result) == "tat");
  // Simultaneous application at every eligible site.
  CHECK(formToString(applyRule(ipa("atata"), r).result) == "adada");
}

TEST_CASE("word-final deletion with _# environment") {
  SoundChangeRule r;
  r.target = FeatureMatcher::anyVowel();
  r.env = Environment::wordFinal();
  r.transform.kind = Transformation::Kind::DeleteSegment;
  CHECK(formToString(applyRule(ipa("pate"), r).result) == "pat");
  CHECK(formToString(applyRule(ipa("paet"), r).result) == "paet");  // not final
}

TEST_CASE("minimal-word constraint: free words never erode below 2 segments") {
  SoundChangeRule r;
  r.target = FeatureMatcher::anyVowel();
  r.env = Environment::wordFinal();
  r.transform.kind = Transformation::Kind::DeleteSegment;
  RuleApplication app = applyRule(ipa("ta"), r);
  CHECK_FALSE(app.changed);
  CHECK(formToString(app.result) == "ta");
  // ...but suffixes may erode to nothing (case-ending erosion).
  RuleApplication suffix = applyRule(ipa("a"), r, true);
  CHECK(suffix.changed);
  CHECK(suffix.result.empty());
}

TEST_CASE("word-initial fortition with #_ environment") {
  // v -> b: manner hardens to stop, labiodental shifts to bilabial (there is
  // no plain labiodental stop).
  SoundChangeRule r;
  r.target = FeatureMatcher::anyConsonant();
  r.target.place = Place::Labiodental;
  r.target.manner = Manner::Fricative;
  r.target.voiced = true;
  r.env = Environment::wordInitial();
  r.transform.kind = Transformation::Kind::SetFeatures;
  r.transform.set.manner = Manner::Stop;
  r.transform.set.place = Place::Bilabial;
  CHECK(formToString(applyRule(ipa("vata"), r).result) == "bata");
  CHECK(formToString(applyRule(ipa("avata"), r).result) == "avata");
}

TEST_CASE("palatalization before front vowels only") {
  SoundChangeRule r;
  r.target = FeatureMatcher::anyConsonant();
  r.target.place = Place::Velar;
  r.target.manner = Manner::Stop;
  r.target.voiced = false;
  r.env = Environment::beforeSegment(FeatureMatcher::frontVowel());
  r.transform.kind = Transformation::Kind::SetFeatures;
  r.transform.set.place = Place::Postalveolar;
  r.transform.set.manner = Manner::Affricate;

  CHECK(formToString(applyRule(ipa("kenti"), r).result) == "tʃenti");
  CHECK(formToString(applyRule(ipa("ki"), r).result) == "tʃi");
  // Back vowel: no change.
  CHECK(formToString(applyRule(ipa("ko"), r).result) == "ko");
}

TEST_CASE("nasal place assimilation copies from the right neighbor") {
  SoundChangeRule r;
  r.target = FeatureMatcher::anyConsonant();
  r.target.manner = Manner::Nasal;
  FeatureMatcher stop = FeatureMatcher::anyConsonant();
  stop.manner = Manner::Stop;
  r.env = Environment::beforeSegment(stop);
  r.transform.kind = Transformation::Kind::CopyFromNeighbor;
  r.transform.copyFromLeft = false;
  r.transform.copyPlace = true;
  CHECK(formToString(applyRule(ipa("anpa"), r).result) == "ampa");
  CHECK(formToString(applyRule(ipa("anka"), r).result) == "aŋka");
}

TEST_CASE("epenthesis inserts a vowel inside a cluster") {
  SoundChangeRule r;
  r.target = FeatureMatcher::anyConsonant();
  r.env = Environment::beforeSegment(FeatureMatcher::anyConsonant());
  r.transform.kind = Transformation::Kind::Insert;
  Features e;
  e.type = SegType::Vowel;
  e.height = Height::CloseMid;
  e.backness = Backness::Front;
  r.transform.inserted = e;
  r.transform.insertAfter = true;
  CHECK(formToString(applyRule(ipa("patra"), r).result) == "patera");
}

TEST_CASE("metathesis swaps liquid with preceding vowel: CVr -> CrV") {
  SoundChangeRule r;
  r.target = FeatureMatcher::anyConsonant();
  r.target.manner = Manner::Trill;
  r.env = Environment::afterSegment(FeatureMatcher::anyVowel());
  r.transform.kind = Transformation::Kind::Metathesize;
  CHECK(formToString(applyRule(ipa("tarka"), r).result) == "traka");
}

TEST_CASE("NonInitialVowel position approximates unstressed targets") {
  SoundChangeRule r;
  r.target = FeatureMatcher::anyVowel();
  r.position = PositionReq::NonInitialVowel;
  r.transform.kind = Transformation::Kind::SetFeatures;
  r.transform.set.height = Height::Mid;
  r.transform.set.backness = Backness::Central;
  r.transform.set.rounded = false;
  // First vowel (stressed) keeps quality; later vowels reduce to schwa.
  CHECK(formToString(applyRule(ipa("patera"), r).result) == "patərə");
}

TEST_CASE("all 12 category generators instantiate against Proto-X phonemes") {
  Language protoX = buildProtoX();
  std::vector<PhonemeId> inv = protoX.activeInventory();
  RuleLibrary lib;

  for (std::size_t c = 0; c < kNumCategories; ++c) {
    // Some categories sample variants; try a few RNG streams so a variant
    // miss (e.g. no voiced fricatives for fortition) cannot fail the test.
    bool instantiated = false;
    bool applied = false;
    for (std::uint64_t seed = 1; seed <= 8 && !applied; ++seed) {
      Rng rng(seed * 7919);
      auto rule = lib.instantiate(static_cast<SCCategory>(c), inv, rng);
      if (!rule) continue;
      instantiated = true;
      CHECK_FALSE(rule->description.empty());
      // The rule must be able to change at least one plausible word: real
      // vocabulary, plus probes for clusters Proto-X happens to lack (e.g.
      // heterorganic nasal+stop for assimilation).
      for (const LexicalEntry& e : protoX.lexicon.entries()) {
        if (applyRule(e.form, *rule).changed) {
          applied = true;
          break;
        }
      }
      for (const char* probe : {"anpa", "tarka", "patra", "wunto"}) {
        if (applied) break;
        if (applyRule(ipa(probe), *rule).changed) applied = true;
      }
    }
    CAPTURE(c);
    CHECK(instantiated);
    CHECK(applied);
  }
}

TEST_CASE("suffix mode: intervocalic rules can reach the suffix start") {
  // Ending "es" after a (stem-final) vowel: the s is not intervocalic, but
  // a lenition of V_V type must see the initial e as following a stem vowel.
  SoundChangeRule r = lenitionRule();
  // "eti" as a suffix: t sits between vowels within the suffix.
  CHECK(formToString(applyRule(ipa("eti"), r, true).result) == "edi");
  // "ta": t follows the virtual stem vowel but no vowel precedes inside the
  // form in word mode.
  CHECK(applyRule(ipa("ta"), r, false).changed == false);
}
