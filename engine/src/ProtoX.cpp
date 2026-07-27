#include "lang/ProtoX.h"

#include <stdexcept>

#include <set>
#include <string>

#include "lang/CoreVocabulary.h"
#include "lang/Phonemes.h"
#include "lang/Rng.h"

namespace lang {
namespace {

PhonemicForm ipa(const char* text) {
  auto form = parseForm(text);
  if (!form) throw std::logic_error(std::string("unparseable IPA: ") + text);
  return *form;
}

void addWord(Language& l, MeaningId id, const char* gloss, const char* form,
             WordClass wc, float freq, std::uint16_t decl = 0,
             std::uint8_t gender = 0) {
  LexicalEntry e;
  e.meaning = id;
  e.gloss = gloss;
  e.form = ipa(form);
  e.wordClass = wc;
  e.frequency = freq;
  e.declensionClass = decl;
  e.gender = gender;
  l.lexicon.add(std::move(e));
}

// Proto-X is a fictional language, so its share of the conversational
// vocabulary is generated rather than transcribed: a deterministic root per
// concept id, built from Proto-X's own phonotactics (the hand-written words
// above are the model). Same id -> same root, always.
PhonemicForm protoRoot(MeaningId id, std::set<std::string>& taken) {
  static const char* kOnsets[] = {"p", "t", "k", "b", "d", "g", "m", "n", "s",
                                  "w", "j", "r", "l", "f", "pr", "tr", "kr",
                                  "br", "dr", "gn", "sw", "gw", "kw", "st",
                                  "sp", "wr", "pl", "kl", ""};
  static const char* kNuclei[] = {"a", "e", "i", "o", "u"};
  static const char* kCodas[] = {"", "", "", "s", "n", "r", "l", "m", "t", "k"};

  for (std::uint64_t salt = 0; salt < 64; ++salt) {
    Rng rng(Rng::mix(id, salt, 0x9E3779B97F4A7C15ULL));
    const int syllables = 2 + (rng.below(10) < 2 ? 1 : 0);
    std::string text;
    for (int i = 0; i < syllables; ++i) {
      text += kOnsets[rng.below(std::size(kOnsets))];
      text += kNuclei[rng.below(std::size(kNuclei))];
      // Only the last syllable may close, keeping roots pronounceable.
      if (i + 1 == syllables) text += kCodas[rng.below(std::size(kCodas))];
    }
    if (text.size() < 3) continue;
    if (!taken.insert(text).second) continue;  // keep every root distinct
    if (auto form = parseForm(text)) return *form;
    taken.erase(text);
  }
  return {};
}

void addCoreVocabulary(Language& l) {
  std::set<std::string> taken;
  for (const LexicalEntry& e : l.lexicon.entries())
    taken.insert(formToString(e.form));
  for (const ConceptRow& c : coreVocabulary()) {
    PhonemicForm form = protoRoot(c.id, taken);
    if (form.empty()) continue;
    LexicalEntry e;
    e.meaning = c.id;
    e.gloss = c.en;
    e.form = std::move(form);
    e.wordClass = c.wordClass;
    e.frequency = c.frequency;
    // Consonant stems take the first declension, vowel stems the second.
    e.declensionClass = isVowel(e.form.back()) ? 1 : 0;
    e.gender = static_cast<std::uint8_t>(c.id % 3);
    l.lexicon.add(std::move(e));
  }
}

}  // namespace

Language buildProtoX() {
  Language l;
  l.id = 0;
  l.name = "Proto-X";
  l.birthGen = 0;

  // --- Vocabulary (PRD 2/21 examples + core vocabulary for diffusion). ---
  addWord(l, 1, "father", "pater", WordClass::Noun, 0.82f, 0, 0);
  addWord(l, 2, "water", "watar", WordClass::Noun, 0.85f, 1, 2);
  addWord(l, 3, "new", "newa", WordClass::Adjective, 0.70f);
  addWord(l, 4, "hundred", "kenti", WordClass::Numeral, 0.45f);
  addWord(l, 5, "that", "to", WordClass::Determiner, 0.95f);
  addWord(l, 6, "one", "unos", WordClass::Numeral, 0.90f, 1, 0);
  addWord(l, 7, "go", "gami", WordClass::Verb, 0.92f);
  addWord(l, 8, "mother", "mater", WordClass::Noun, 0.80f, 0, 1);
  addWord(l, 9, "fire", "fogo", WordClass::Noun, 0.65f, 1, 2);
  addWord(l, 10, "sun", "sawel", WordClass::Noun, 0.60f, 0, 1);
  addWord(l, 11, "moon", "menos", WordClass::Noun, 0.50f, 1, 1);
  addWord(l, 12, "night", "nokti", WordClass::Noun, 0.66f, 0, 1);
  addWord(l, 13, "dog", "kuno", WordClass::Noun, 0.55f, 1, 0);
  addWord(l, 14, "fish", "piski", WordClass::Noun, 0.48f, 0, 0);
  addWord(l, 15, "eye", "okulo", WordClass::Noun, 0.72f, 1, 2);
  addWord(l, 16, "ear", "awso", WordClass::Noun, 0.52f, 1, 2);
  addWord(l, 17, "tooth", "dento", WordClass::Noun, 0.58f, 1, 0);
  addWord(l, 18, "blood", "kruwo", WordClass::Noun, 0.62f, 1, 2);
  addWord(l, 19, "tree", "dorwo", WordClass::Noun, 0.57f, 1, 0);
  addWord(l, 20, "stone", "petra", WordClass::Noun, 0.56f, 0, 1);
  addWord(l, 21, "big", "mega", WordClass::Adjective, 0.75f);
  addWord(l, 22, "small", "minu", WordClass::Adjective, 0.68f);
  addWord(l, 23, "eat", "edo", WordClass::Verb, 0.88f);
  addWord(l, 24, "drink", "bibo", WordClass::Verb, 0.78f);
  addWord(l, 25, "see", "wido", WordClass::Verb, 0.86f);
  addWord(l, 26, "sleep", "swepo", WordClass::Verb, 0.64f);
  addWord(l, 27, "I", "ego", WordClass::Pronoun, 0.97f);
  addWord(l, 28, "you", "tu", WordClass::Pronoun, 0.96f);
  addWord(l, 29, "we", "nos", WordClass::Pronoun, 0.89f);
  addWord(l, 30, "give", "dono", WordClass::Verb, 0.74f);
  addWord(l, 31, "take", "kapo", WordClass::Verb, 0.71f);
  addWord(l, 32, "bird", "awis", WordClass::Noun, 0.46f, 0, 1);
  addWord(l, 33, "name", "nomen", WordClass::Noun, 0.63f, 0, 2);
  addWord(l, 34, "man", "wiro", WordClass::Noun, 0.77f, 1, 0);
  addWord(l, 35, "woman", "gwena", WordClass::Noun, 0.76f, 0, 1);
  addWord(l, 36, "child", "puero", WordClass::Noun, 0.73f, 1, 0);
  addWord(l, 37, "house", "domo", WordClass::Noun, 0.69f, 1, 2);
  addWord(l, 38, "book", "libro", WordClass::Noun, 0.44f, 1, 2);
  addWord(l, 39, "know", "gno", WordClass::Verb, 0.84f);
  addWord(l, 40, "come", "gwemo", WordClass::Verb, 0.83f);

  // Grammatical markers (translation PRD): evolve like ordinary words.
  addWord(l, concepts::kPastMarker, "PAST", "ba", WordClass::Particle, 0.99f);
  addWord(l, concepts::kPluralMarker, "PL", "es", WordClass::Particle, 0.99f);
  addWord(l, concepts::kNegationMarker, "NEG", "ne", WordClass::Particle,
          0.99f);

  addCoreVocabulary(l);

  // --- Grammar (PRD 2: SOV, 6 cases, no articles, 3 genders). ---
  Grammar& g = l.grammar;
  g.wordOrder = WordOrder::SOV;
  g.tenseSystem = TenseSystem::PresentPast;
  g.articleSystem = ArticleSystem::None;
  g.grammaticalGenders = 3;
  g.subjectAgreement = true;
  g.objectAgreement = false;

  g.caseSystem.cases = {GCase::Nominative, GCase::Accusative, GCase::Genitive,
                        GCase::Dative,     GCase::Ablative,   GCase::Locative};

  Paradigm first;  // consonant stems
  first.declensionClass = 0;
  first.endings[static_cast<std::size_t>(GCase::Nominative)] = ipa("s");
  first.endings[static_cast<std::size_t>(GCase::Accusative)] = ipa("m");
  first.endings[static_cast<std::size_t>(GCase::Genitive)] = ipa("es");
  first.endings[static_cast<std::size_t>(GCase::Dative)] = ipa("ei");
  first.endings[static_cast<std::size_t>(GCase::Ablative)] = ipa("ed");
  first.endings[static_cast<std::size_t>(GCase::Locative)] = ipa("i");

  Paradigm second;  // o-stems
  second.declensionClass = 1;
  second.endings[static_cast<std::size_t>(GCase::Nominative)] = ipa("os");
  second.endings[static_cast<std::size_t>(GCase::Accusative)] = ipa("om");
  second.endings[static_cast<std::size_t>(GCase::Genitive)] = ipa("osjo");
  second.endings[static_cast<std::size_t>(GCase::Dative)] = ipa("oi");
  second.endings[static_cast<std::size_t>(GCase::Ablative)] = ipa("od");
  second.endings[static_cast<std::size_t>(GCase::Locative)] = ipa("oi");

  g.caseSystem.paradigms = {first, second};

  // --- Grammaticalization chains (PRD 14). ---
  l.chains.push_back({5, GrammaticalizationTarget::DefiniteArticle,
                      GrammaticalizationStage::Lexical, 0});
  l.chains.push_back({6, GrammaticalizationTarget::IndefiniteArticle,
                      GrammaticalizationStage::Lexical, 0});
  l.chains.push_back({7, GrammaticalizationTarget::FutureMarker,
                      GrammaticalizationStage::Lexical, 0});

  return l;
}

}  // namespace lang
