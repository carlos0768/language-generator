#include "doctest.h"
#include "lang/Features.h"
#include "lang/Phonemes.h"

using namespace lang;

namespace {

Features consonant(Place p, Manner m, bool voiced) {
  Features f;
  f.type = SegType::Consonant;
  f.place = p;
  f.manner = m;
  f.voiced = voiced;
  return f;
}

Features vowel(Height h, Backness b, bool rounded = false) {
  Features f;
  f.type = SegType::Vowel;
  f.height = h;
  f.backness = b;
  f.rounded = rounded;
  return f;
}

}  // namespace

TEST_CASE("encode/decode round-trips consonants and vowels") {
  Features k = consonant(Place::Velar, Manner::Stop, false);
  CHECK(decode(encode(k)) == k);

  Features u = vowel(Height::Close, Backness::Back, true);
  CHECK(decode(encode(u)) == u);

  Features aspirated = k;
  aspirated.aspirated = true;
  CHECK(decode(encode(aspirated)) == aspirated);
  CHECK(encode(aspirated) != encode(k));

  Features nasalized = vowel(Height::Open, Backness::Front);
  nasalized.nasal = true;
  CHECK(decode(encode(nasalized)) == nasalized);
}

TEST_CASE("isVowel/isConsonant classify packed ids") {
  CHECK(isConsonant(encode(consonant(Place::Bilabial, Manner::Stop, false))));
  CHECK(isVowel(encode(vowel(Height::Close, Backness::Front))));
  CHECK_FALSE(isVowel(encode(consonant(Place::Velar, Manner::Stop, true))));
}

TEST_CASE("FeatureMatcher natural classes") {
  PhonemeId k = encode(consonant(Place::Velar, Manner::Stop, false));
  PhonemeId g = encode(consonant(Place::Velar, Manner::Stop, true));
  PhonemeId t = encode(consonant(Place::Alveolar, Manner::Stop, false));
  PhonemeId i = encode(vowel(Height::Close, Backness::Front));
  PhonemeId u = encode(vowel(Height::Close, Backness::Back, true));

  FeatureMatcher voicelessVelarStop;
  voicelessVelarStop.type = SegType::Consonant;
  voicelessVelarStop.place = Place::Velar;
  voicelessVelarStop.manner = Manner::Stop;
  voicelessVelarStop.voiced = false;
  CHECK(voicelessVelarStop.matches(k));
  CHECK_FALSE(voicelessVelarStop.matches(g));  // voiced
  CHECK_FALSE(voicelessVelarStop.matches(t));  // wrong place
  CHECK_FALSE(voicelessVelarStop.matches(i));  // vowel

  FeatureMatcher front = FeatureMatcher::frontVowel();
  CHECK(front.matches(i));
  CHECK_FALSE(front.matches(u));

  FeatureMatcher anyV = FeatureMatcher::anyVowel();
  CHECK(anyV.matches(i));
  CHECK(anyV.matches(u));
  CHECK_FALSE(anyV.matches(k));
}

TEST_CASE("FeatureDelta applies only set fields") {
  Features t = consonant(Place::Alveolar, Manner::Stop, false);
  FeatureDelta voice;
  voice.voiced = true;
  Features d = voice.apply(t);
  CHECK(d.voiced);
  CHECK(d.place == Place::Alveolar);
  CHECK(d.manner == Manner::Stop);
}

TEST_CASE("IPA symbols and parsing round-trip common phonemes") {
  for (const char* sym :
       {"p", "b", "t", "d", "k", "g", "f", "v", "s", "z", "m", "n", "r", "l",
        "w", "j", "h", "a", "e", "i", "o", "u"}) {
    auto f = featuresForSymbol(sym);
    REQUIRE_MESSAGE(f.has_value(), sym);
    CHECK(ipaSymbol(*f) == sym);
  }
  // Digraph affricates.
  auto tsh = featuresForSymbol("tʃ");
  REQUIRE(tsh.has_value());
  CHECK(tsh->manner == Manner::Affricate);
  CHECK(tsh->place == Place::Postalveolar);
}

TEST_CASE("parseForm/formToString round-trip") {
  auto form = parseForm("pater");
  REQUIRE(form.has_value());
  CHECK(form->size() == 5);
  CHECK(formToString(*form) == "pater");

  auto affricate = parseForm("tʃenti");
  REQUIRE(affricate.has_value());
  CHECK(affricate->size() == 5);  // tʃ is ONE phoneme
  CHECK(formToString(*affricate) == "tʃenti");

  CHECK_FALSE(parseForm("q9!").has_value());
}
