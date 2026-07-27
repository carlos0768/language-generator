#include "lang/SampleLanguages.h"

#include "lang/CoreVocabulary.h"
#include "lang/Translation.h"

#include <stdexcept>

#include "lang/Phonemes.h"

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

// Adds the generated conversational vocabulary. Japanese forms come from the
// kana reading, English forms from the CMUdict-derived IPA, so both sides are
// real pronunciations rather than hand transcriptions.
void addCoreVocabulary(Language& l, bool japanese) {
  for (const ConceptRow& c : coreVocabulary()) {
    const std::string text = japanese ? kanaToIpa(c.jaKana) : c.enIpa;
    auto form = parseForm(text);
    if (!form || form->empty()) continue;  // unpronounceable: skip, never guess
    LexicalEntry e;
    e.meaning = c.id;
    e.gloss = japanese ? c.ja : c.en;
    e.form = *form;
    e.wordClass = c.wordClass;
    e.frequency = c.frequency;
    l.lexicon.add(std::move(e));
  }
}

}  // namespace

Language buildJapanese() {
  Language l;
  l.id = 0;
  l.name = "日本語";
  l.birthGen = 0;

  // Phonology notes: Japanese r is the tap ɾ; u is unrounded ɯ; hi/hya use
  // the palatal fricative ç; shi/chi/tsu use ʃ/tʃ/ts approximations.
  addWord(l, 1, "父", "tʃitʃi", WordClass::Noun, 0.82f);
  addWord(l, 2, "水", "mizɯ", WordClass::Noun, 0.85f);
  addWord(l, 3, "新しい", "ataɾaʃiː", WordClass::Adjective, 0.70f);
  addWord(l, 4, "百", "çakɯ", WordClass::Numeral, 0.45f);
  addWord(l, 5, "それ", "soɾe", WordClass::Determiner, 0.95f);
  addWord(l, 6, "一つ", "çitotsɯ", WordClass::Numeral, 0.90f);
  addWord(l, 7, "行く", "ikɯ", WordClass::Verb, 0.92f);
  addWord(l, 8, "母", "haha", WordClass::Noun, 0.80f);
  addWord(l, 9, "火", "çi", WordClass::Noun, 0.65f);
  addWord(l, 10, "太陽", "taijoː", WordClass::Noun, 0.60f);
  addWord(l, 11, "月", "tsɯki", WordClass::Noun, 0.50f);
  addWord(l, 12, "夜", "joɾɯ", WordClass::Noun, 0.66f);
  addWord(l, 13, "犬", "inɯ", WordClass::Noun, 0.55f);
  addWord(l, 14, "魚", "sakana", WordClass::Noun, 0.48f);
  addWord(l, 15, "目", "me", WordClass::Noun, 0.72f);
  addWord(l, 16, "耳", "mimi", WordClass::Noun, 0.52f);
  addWord(l, 17, "歯", "ha", WordClass::Noun, 0.58f);
  addWord(l, 18, "血", "tʃi", WordClass::Noun, 0.62f);
  addWord(l, 19, "木", "ki", WordClass::Noun, 0.57f);
  addWord(l, 20, "石", "iʃi", WordClass::Noun, 0.56f);
  addWord(l, 21, "大きい", "oːkiː", WordClass::Adjective, 0.75f);
  addWord(l, 22, "小さい", "tʃiːsai", WordClass::Adjective, 0.68f);
  addWord(l, 23, "食べる", "tabeɾɯ", WordClass::Verb, 0.88f);
  addWord(l, 24, "飲む", "nomɯ", WordClass::Verb, 0.78f);
  addWord(l, 25, "見る", "miɾɯ", WordClass::Verb, 0.86f);
  addWord(l, 26, "寝る", "neɾɯ", WordClass::Verb, 0.64f);
  addWord(l, 27, "私", "wataʃi", WordClass::Pronoun, 0.97f);
  addWord(l, 28, "あなた", "anata", WordClass::Pronoun, 0.96f);
  addWord(l, 29, "我々", "waɾewaɾe", WordClass::Pronoun, 0.89f);
  addWord(l, 30, "与える", "ataeɾɯ", WordClass::Verb, 0.74f);
  addWord(l, 31, "取る", "toɾɯ", WordClass::Verb, 0.71f);
  addWord(l, 32, "鳥", "toɾi", WordClass::Noun, 0.46f);
  addWord(l, 33, "名前", "namae", WordClass::Noun, 0.63f);
  addWord(l, 34, "男", "otoko", WordClass::Noun, 0.77f);
  addWord(l, 35, "女", "onna", WordClass::Noun, 0.76f);
  addWord(l, 36, "子供", "kodomo", WordClass::Noun, 0.73f);
  addWord(l, 37, "家", "ie", WordClass::Noun, 0.69f);
  addWord(l, 38, "本", "hon", WordClass::Noun, 0.44f);
  addWord(l, 39, "知る", "ʃiɾɯ", WordClass::Verb, 0.84f);
  addWord(l, 40, "来る", "kɯɾɯ", WordClass::Verb, 0.83f);

  // Grammatical markers (translation PRD): た/たち/ない/か evolve like words.
  addWord(l, concepts::kPastMarker, "PAST", "ta", WordClass::Particle, 0.99f);
  addWord(l, concepts::kPluralMarker, "PL", "tatʃi", WordClass::Particle,
          0.99f);
  addWord(l, concepts::kNegationMarker, "NEG", "nai", WordClass::Particle,
          0.99f);
  addWord(l, concepts::kQuestionMarker, "Q", "ka", WordClass::Particle,
          0.99f);

  addCoreVocabulary(l, /*japanese=*/true);

  Grammar& g = l.grammar;
  g.wordOrder = WordOrder::SOV;
  g.tenseSystem = TenseSystem::PresentPast;  // past / non-past
  g.articleSystem = ArticleSystem::None;
  g.grammaticalGenders = 0;
  g.subjectAgreement = false;
  g.objectAgreement = false;

  // Case particles as agglutinative endings (one "declension": particles do
  // not vary by noun class).
  g.caseSystem.cases = {GCase::Nominative, GCase::Accusative, GCase::Genitive,
                        GCase::Dative,     GCase::Ablative,   GCase::Locative};
  Paradigm particles;
  particles.declensionClass = 0;
  particles.endings[static_cast<std::size_t>(GCase::Nominative)] = ipa("ga");
  particles.endings[static_cast<std::size_t>(GCase::Accusative)] = ipa("o");
  particles.endings[static_cast<std::size_t>(GCase::Genitive)] = ipa("no");
  particles.endings[static_cast<std::size_t>(GCase::Dative)] = ipa("ni");
  particles.endings[static_cast<std::size_t>(GCase::Ablative)] = ipa("kaɾa");
  particles.endings[static_cast<std::size_t>(GCase::Locative)] = ipa("de");
  g.caseSystem.paradigms = {particles};

  l.chains.push_back({5, GrammaticalizationTarget::DefiniteArticle,
                      GrammaticalizationStage::Lexical, 0});
  l.chains.push_back({6, GrammaticalizationTarget::IndefiniteArticle,
                      GrammaticalizationStage::Lexical, 0});
  l.chains.push_back({7, GrammaticalizationTarget::FutureMarker,
                      GrammaticalizationStage::Lexical, 0});
  return l;
}

Language buildEnglish() {
  Language l;
  l.id = 0;
  l.name = "英語";
  l.birthGen = 0;

  // Phonology notes: English r is the approximant ɹ; diphthongs are vowel +
  // glide sequences (night = najt, go = gow).
  addWord(l, 1, "father", "fɑðəɹ", WordClass::Noun, 0.82f);
  addWord(l, 2, "water", "wɔtəɹ", WordClass::Noun, 0.85f);
  addWord(l, 3, "new", "nju", WordClass::Adjective, 0.70f);
  addWord(l, 4, "hundred", "hʌndɹəd", WordClass::Numeral, 0.45f);
  addWord(l, 5, "that", "ðæt", WordClass::Determiner, 0.95f);
  addWord(l, 6, "one", "wʌn", WordClass::Numeral, 0.90f);
  addWord(l, 7, "go", "gow", WordClass::Verb, 0.92f);
  addWord(l, 8, "mother", "mʌðəɹ", WordClass::Noun, 0.80f);
  addWord(l, 9, "fire", "fajəɹ", WordClass::Noun, 0.65f);
  addWord(l, 10, "sun", "sʌn", WordClass::Noun, 0.60f);
  addWord(l, 11, "moon", "mun", WordClass::Noun, 0.50f);
  addWord(l, 12, "night", "najt", WordClass::Noun, 0.66f);
  addWord(l, 13, "dog", "dɔg", WordClass::Noun, 0.55f);
  addWord(l, 14, "fish", "fɪʃ", WordClass::Noun, 0.48f);
  addWord(l, 15, "eye", "aj", WordClass::Noun, 0.72f);
  addWord(l, 16, "ear", "ɪɹ", WordClass::Noun, 0.52f);
  addWord(l, 17, "tooth", "tuθ", WordClass::Noun, 0.58f);
  addWord(l, 18, "blood", "blʌd", WordClass::Noun, 0.62f);
  addWord(l, 19, "tree", "tɹi", WordClass::Noun, 0.57f);
  addWord(l, 20, "stone", "stown", WordClass::Noun, 0.56f);
  addWord(l, 21, "big", "bɪg", WordClass::Adjective, 0.75f);
  addWord(l, 22, "small", "smɔl", WordClass::Adjective, 0.68f);
  addWord(l, 23, "eat", "it", WordClass::Verb, 0.88f);
  addWord(l, 24, "drink", "dɹɪŋk", WordClass::Verb, 0.78f);
  addWord(l, 25, "see", "si", WordClass::Verb, 0.86f);
  addWord(l, 26, "sleep", "slip", WordClass::Verb, 0.64f);
  addWord(l, 27, "I", "aj", WordClass::Pronoun, 0.97f);
  addWord(l, 28, "you", "ju", WordClass::Pronoun, 0.96f);
  addWord(l, 29, "we", "wi", WordClass::Pronoun, 0.89f);
  addWord(l, 30, "give", "gɪv", WordClass::Verb, 0.74f);
  addWord(l, 31, "take", "tejk", WordClass::Verb, 0.71f);
  addWord(l, 32, "bird", "bəɹd", WordClass::Noun, 0.46f);
  addWord(l, 33, "name", "nejm", WordClass::Noun, 0.63f);
  addWord(l, 34, "man", "mæn", WordClass::Noun, 0.77f);
  addWord(l, 35, "woman", "wʊmən", WordClass::Noun, 0.76f);
  addWord(l, 36, "child", "tʃajld", WordClass::Noun, 0.73f);
  addWord(l, 37, "house", "haws", WordClass::Noun, 0.69f);
  addWord(l, 38, "book", "bʊk", WordClass::Noun, 0.44f);
  addWord(l, 39, "know", "now", WordClass::Verb, 0.84f);
  addWord(l, 40, "come", "kʌm", WordClass::Verb, 0.83f);

  // Grammatical markers: -ed, -s, not; born-grammaticalized articles.
  addWord(l, concepts::kPastMarker, "PAST", "d", WordClass::Particle, 0.99f);
  addWord(l, concepts::kPluralMarker, "PL", "z", WordClass::Particle, 0.99f);
  addWord(l, concepts::kNegationMarker, "NEG", "nɑt", WordClass::Particle,
          0.99f);
  addWord(l, concepts::kDefiniteArticle, "the", "ðə", WordClass::Determiner,
          0.99f);
  addWord(l, concepts::kIndefiniteArticle, "a", "ə", WordClass::Determiner,
          0.99f);

  addCoreVocabulary(l, /*japanese=*/false);

  Grammar& g = l.grammar;
  g.wordOrder = WordOrder::SVO;
  // Future is periphrastic ("will/going to"), not yet a grammatical tense —
  // the go-chain below can innovate it.
  g.tenseSystem = TenseSystem::PresentPast;
  g.articleSystem = ArticleSystem::Both;
  g.grammaticalGenders = 0;
  g.subjectAgreement = true;  // 3sg -s
  g.objectAgreement = false;

  // Residual case: zero nominative vs. genitive -s. When -s erodes away the
  // engine reports the loss of the productive case system.
  g.caseSystem.cases = {GCase::Nominative, GCase::Genitive};
  Paradigm nouns;
  nouns.declensionClass = 0;
  nouns.endings[static_cast<std::size_t>(GCase::Nominative)] = {};  // zero
  nouns.endings[static_cast<std::size_t>(GCase::Genitive)] = ipa("z");
  g.caseSystem.paradigms = {nouns};

  // Articles already exist; the living grammaticalization path is
  // "going to" -> future marker.
  l.chains.push_back({7, GrammaticalizationTarget::FutureMarker,
                      GrammaticalizationStage::Lexical, 0});
  return l;
}

}  // namespace lang
