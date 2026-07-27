#include "lang/Translation.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "lang/CoreVocabulary.h"
#include "lang/Phonemes.h"
#include "lang/RuleApply.h"

namespace lang {

const char* roleName(SemanticRole r) {
  switch (r) {
    case SemanticRole::Agent: return "AGENT";
    case SemanticRole::Patient: return "PATIENT";
    case SemanticRole::Recipient: return "RECIPIENT";
    case SemanticRole::Location: return "LOCATION";
  }
  return "?";
}

namespace {

using nlohmann::json;

// ---------------------------------------------------------------- utf-8 ---

std::size_t utf8Len(unsigned char c) {
  if (c < 0x80) return 1;
  if ((c >> 5) == 0x06) return 2;
  if ((c >> 4) == 0x0E) return 3;
  if ((c >> 3) == 0x1E) return 4;
  return 1;
}

std::uint32_t utf8At(const std::string& s, std::size_t i, std::size_t len) {
  unsigned char c = static_cast<unsigned char>(s[i]);
  if (len == 1) return c;
  std::uint32_t cp = c & (0xFF >> (len + 1));
  for (std::size_t k = 1; k < len && i + k < s.size(); ++k)
    cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
  return cp;
}

// Monospace columns: CJK and kana occupy two cells. Used only for aligning
// the interlinear gloss.
int displayWidth(const std::string& s) {
  int w = 0;
  for (std::size_t i = 0; i < s.size();) {
    std::size_t n = utf8Len(static_cast<unsigned char>(s[i]));
    std::uint32_t cp = utf8At(s, i, n);
    bool combining = (cp >= 0x0300 && cp <= 0x036F) ||
                     (cp >= 0x1AB0 && cp <= 0x1AFF) ||
                     (cp >= 0x1DC0 && cp <= 0x1DFF) ||
                     (cp >= 0x20D0 && cp <= 0x20FF);
    bool wide = cp >= 0x1100 && !(cp >= 0x2000 && cp < 0x3000);
    w += combining ? 0 : (wide ? 2 : 1);
    i += n;
  }
  return w;
}

bool isAsciiOnly(const std::string& s) {
  for (unsigned char c : s)
    if (c >= 0x80) return false;
  return true;
}

std::string lowerAscii(std::string s) {
  for (char& c : s)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

bool endsWith(const std::string& s, const std::string& suffix) {
  return suffix.size() <= s.size() &&
         s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// Strips ASCII/CJK sentence punctuation, reporting a trailing question mark.
std::string stripPunct(const std::string& tok, bool& sawQuestion) {
  static const char* kMarks[] = {"?", "？", "!", "！", ".", "。", ",", "、",
                                 "「", "」", "(", ")", "\""};
  std::string s = tok;
  bool changed = true;
  while (changed && !s.empty()) {
    changed = false;
    for (const char* m : kMarks) {
      std::string mark = m;
      if (endsWith(s, mark)) {
        if (mark == "?" || mark == "？") sawQuestion = true;
        s.erase(s.size() - mark.size());
        changed = true;
        break;
      }
    }
  }
  return s;
}

std::vector<std::string> splitWhitespace(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      if (!cur.empty()) out.push_back(std::move(cur));
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) out.push_back(std::move(cur));
  return out;
}

// ------------------------------------------------------------ state view ---

// One (language, generation) pair, resolved against the simulation's sparse
// histories. Every lookup is a binary search: no state is materialized, so
// any point in time can be addressed (PRD 43/44 historical consistency).
struct StateView {
  const SimulationResult* result = nullptr;
  LanguageStateId id;
  const Grammar* grammar = nullptr;
  const LanguageNode* node = nullptr;

  PhonemicForm form(MeaningId m) const {
    return result->formAt(id.language, m, id.generation);
  }
  std::string text(MeaningId m) const { return formToString(form(m)); }

  const LexicalEntry* entry(MeaningId m) const {
    if (node) {
      if (const LexicalEntry* e = node->finalState.lexicon.find(m)) return e;
    }
    return result->source.lexicon.find(m);
  }

  const std::vector<LexicalEntry>& vocabulary() const {
    if (node && !node->finalState.lexicon.entries().empty())
      return node->finalState.lexicon.entries();
    return result->source.lexicon.entries();
  }

  const GrammaticalizationChain* chain(GrammaticalizationTarget t) const {
    const std::vector<GrammaticalizationChain>* cs =
        node ? &node->finalState.chains : &result->source.chains;
    for (const auto& c : *cs)
      if (c.target == t) return &c;
    return nullptr;
  }

  std::string languageName() const { return node ? node->name : result->source.name; }

  // The paradigm a noun of this declension class inflects with.
  const Paradigm* paradigm(std::uint16_t declClass) const {
    const auto& ps = grammar->caseSystem.paradigms;
    for (const auto& p : ps)
      if (p.declensionClass == declClass) return &p;
    return ps.empty() ? nullptr : &ps.front();
  }
};

bool makeState(const SimulationResult& r, LanguageStateId id, StateView& out,
               std::string& error) {
  const LanguageNode* node = r.node(id.language);
  if (!node) {
    error = "unknown language id " + std::to_string(id.language);
    return false;
  }
  if (id.generation > r.config.generations) {
    error = "generation " + std::to_string(id.generation) +
            " is beyond the simulation (" +
            std::to_string(r.config.generations) + ")";
    return false;
  }
  const Grammar* g = r.grammarAt(id.language, id.generation);
  if (!g) {
    error = "no grammar recorded for language " +
            std::to_string(id.language) + " at generation " +
            std::to_string(id.generation);
    return false;
  }
  out.result = &r;
  out.id = id;
  out.grammar = g;
  out.node = node;
  return true;
}

// ------------------------------------------------------------- role/case ---

GCase caseFor(SemanticRole r) {
  switch (r) {
    case SemanticRole::Agent: return GCase::Nominative;
    case SemanticRole::Patient: return GCase::Accusative;
    case SemanticRole::Recipient: return GCase::Dative;
    case SemanticRole::Location: return GCase::Locative;
  }
  return GCase::Nominative;
}

const char* caseTag(GCase c) {
  switch (c) {
    case GCase::Nominative: return "NOM";
    case GCase::Accusative: return "ACC";
    case GCase::Genitive: return "GEN";
    case GCase::Dative: return "DAT";
    case GCase::Ablative: return "ABL";
    case GCase::Locative: return "LOC";
    case GCase::Instrumental: return "INS";
    case GCase::Vocative: return "VOC";
  }
  return "?";
}

// Surface order of the clause. Verb-final languages keep obliques before the
// verb; verb-initial and verb-medial ones place them after the core.
struct Slot {
  bool verb = false;
  SemanticRole role = SemanticRole::Agent;
};

std::vector<Slot> slotOrder(WordOrder w) {
  const Slot V{true, SemanticRole::Agent};
  const Slot A{false, SemanticRole::Agent};
  const Slot P{false, SemanticRole::Patient};
  const Slot R{false, SemanticRole::Recipient};
  const Slot L{false, SemanticRole::Location};
  switch (w) {
    case WordOrder::SOV: return {A, L, R, P, V};
    case WordOrder::SVO: return {A, V, P, R, L};
    case WordOrder::VSO: return {V, A, P, R, L};
    case WordOrder::VOS: return {V, P, R, L, A};
    case WordOrder::OVS: return {P, V, A, R, L};
    case WordOrder::OSV: return {P, A, R, L, V};
  }
  return {A, V, P, R, L};
}

// Roles in the order unmarked noun phrases appear, used when nothing in the
// input marks them (no case ending, no particle, no adposition).
std::vector<SemanticRole> positionalRoles(WordOrder w) {
  bool objectFirst = (w == WordOrder::VOS || w == WordOrder::OVS ||
                      w == WordOrder::OSV);
  if (objectFirst)
    return {SemanticRole::Patient, SemanticRole::Agent,
            SemanticRole::Recipient, SemanticRole::Location};
  return {SemanticRole::Agent, SemanticRole::Patient, SemanticRole::Recipient,
          SemanticRole::Location};
}

// --------------------------------------------------------------- markers ---

std::string markerText(const StateView& s, MeaningId marker) {
  return s.text(marker);
}

// The definite/indefinite article: either a language born with one (concepts
// 96/97) or the current form of whatever lexical item is grammaticalizing
// into one. Historical consistency comes from `formAt` doing the work.
std::string articleText(const StateView& s, bool definite) {
  MeaningId direct =
      definite ? concepts::kDefiniteArticle : concepts::kIndefiniteArticle;
  std::string t = s.text(direct);
  if (!t.empty()) return t;
  const GrammaticalizationChain* c =
      s.chain(definite ? GrammaticalizationTarget::DefiniteArticle
                       : GrammaticalizationTarget::IndefiniteArticle);
  if (c) return s.text(c->source);
  return {};
}

bool hasDefinite(const Grammar& g) {
  return g.articleSystem == ArticleSystem::DefiniteOnly ||
         g.articleSystem == ArticleSystem::Both;
}
bool hasIndefinite(const Grammar& g) {
  return g.articleSystem == ArticleSystem::IndefiniteOnly ||
         g.articleSystem == ArticleSystem::Both;
}

// --------------------------------------------------------- analysis input ---

// A token after dictionary lookup. Features found on the token itself (a
// particle, a suffix, an inflected form) are recorded here and folded into
// the clause afterwards.
struct Tok {
  std::string text;
  bool known = false;
  bool isFunction = false;   // consumed, contributes no node
  MeaningId meaning = 0;
  WordClass wordClass = WordClass::Other;

  bool plural = false;
  bool past = false;
  bool future = false;
  bool negated = false;
  bool question = false;
  SDefiniteness definiteness = SDefiniteness::Unspecified;
  bool roleKnown = false;
  SemanticRole role = SemanticRole::Agent;
  bool attachesLeft = false;  // particle: applies to the preceding phrase
  bool chunkFinalOnly = false;  // e.g. the question particle か

  // Out-of-inventory word usable as a borrowed noun (kana or IPA input).
  PhonemicForm loanForm;
  std::string loanGloss;
};

// Reads an unknown token as a potential loanword: kana is transliterated,
// anything else must already parse as IPA. Empty form = not borrowable.
PhonemicForm loanFormFor(const std::string& token) {
  std::string ipa = kanaToIpa(token);
  if (ipa.empty() && isAsciiOnly(token)) ipa = token;
  if (ipa.empty()) return {};
  auto parsed = parseForm(ipa);
  if (!parsed || parsed->size() < 2) return {};  // single segments: too noisy
  return *parsed;
}

// Surface -> token lookup. With a conversational vocabulary of thousands of
// words this is rebuilt per analysis, so both construction and longest-match
// scanning are hashed rather than linear.
struct StringHash {
  using is_transparent = void;
  std::size_t operator()(std::string_view s) const {
    return std::hash<std::string_view>{}(s);
  }
};

struct Dict {
  std::unordered_map<std::string, Tok, StringHash, std::equal_to<>> byKey;
  std::vector<std::size_t> lengths;  // distinct key lengths, longest first

  void add(const std::string& key, Tok t) {
    if (key.empty()) return;
    t.text = key;
    byKey.emplace(key, std::move(t));  // first definition wins: deterministic
  }

  void sortLongestFirst() {
    std::vector<std::size_t> seen;
    for (const auto& [key, tok] : byKey) seen.push_back(key.size());
    std::sort(seen.begin(), seen.end(), std::greater<>());
    seen.erase(std::unique(seen.begin(), seen.end()), seen.end());
    lengths = std::move(seen);
  }

  const Tok* find(std::string_view key) const {
    auto it = byKey.find(key);
    return it == byKey.end() ? nullptr : &it->second;
  }

  // Longest match starting at `pos`; returns byte length matched.
  std::size_t matchAt(const std::string& s, std::size_t pos,
                      const Tok** out) const {
    const std::size_t avail = s.size() - pos;
    for (std::size_t len : lengths) {
      if (len > avail) continue;
      const Tok* hit = find(std::string_view(s).substr(pos, len));
      if (!hit) continue;
      // A chunk-final-only entry (the question particle か) must not split
      // words like かじる mid-chunk.
      if (hit->chunkFinalOnly && pos + len != s.size()) continue;
      *out = hit;
      return len;
    }
    return 0;
  }
};

Tok contentTok(MeaningId m, WordClass wc) {
  Tok t;
  t.known = true;
  t.meaning = m;
  t.wordClass = wc;
  return t;
}

// English glosses: the bundled English source and Proto-X both gloss in
// English, so one table serves both.
void addEnglishFunctionWords(Dict& d) {
  auto fn = [&](const char* w, void (*set)(Tok&)) {
    Tok t;
    t.known = true;
    t.isFunction = true;
    set(t);
    d.add(w, t);
  };
  fn("the", [](Tok& t) { t.definiteness = SDefiniteness::Definite; });
  fn("a", [](Tok& t) { t.definiteness = SDefiniteness::Indefinite; });
  fn("an", [](Tok& t) { t.definiteness = SDefiniteness::Indefinite; });
  fn("not", [](Tok& t) { t.negated = true; });
  fn("dont", [](Tok& t) { t.negated = true; });
  fn("don't", [](Tok& t) { t.negated = true; });
  fn("doesnt", [](Tok& t) { t.negated = true; });
  fn("doesn't", [](Tok& t) { t.negated = true; });
  fn("didnt", [](Tok& t) { t.negated = true; t.past = true; });
  fn("didn't", [](Tok& t) { t.negated = true; t.past = true; });
  fn("did", [](Tok& t) { t.past = true; });
  fn("was", [](Tok& t) { t.past = true; });
  fn("were", [](Tok& t) { t.past = true; });
  fn("will", [](Tok& t) { t.future = true; });
  fn("shall", [](Tok& t) { t.future = true; });
  fn("to", [](Tok& t) {
    t.roleKnown = true;
    t.role = SemanticRole::Recipient;
  });
  fn("in", [](Tok& t) {
    t.roleKnown = true;
    t.role = SemanticRole::Location;
  });
  fn("at", [](Tok& t) {
    t.roleKnown = true;
    t.role = SemanticRole::Location;
  });
  fn("on", [](Tok& t) {
    t.roleKnown = true;
    t.role = SemanticRole::Location;
  });
  fn("is", [](Tok&) {});
  fn("are", [](Tok&) {});
  fn("am", [](Tok&) {});
  fn("do", [](Tok&) {});
  fn("does", [](Tok&) {});
}

struct Irregular {
  const char* surface;
  const char* base;
  bool past;
  bool plural;
};

const Irregular kEnglishIrregulars[] = {
    {"ate", "eat", true, false},      {"saw", "see", true, false},
    {"went", "go", true, false},      {"came", "come", true, false},
    {"gave", "give", true, false},    {"took", "take", true, false},
    {"slept", "sleep", true, false},  {"knew", "know", true, false},
    {"drank", "drink", true, false},  {"men", "man", false, true},
    {"women", "woman", false, true},  {"children", "child", false, true},
    {"teeth", "tooth", false, true},  {"feet", "foot", false, true},
    {"fish", "fish", false, false},
};

struct JaParticle {
  const char* surface;
  SemanticRole role;
};

const JaParticle kJapaneseParticles[] = {
    {"が", SemanticRole::Agent},     {"は", SemanticRole::Agent},
    {"を", SemanticRole::Patient},   {"に", SemanticRole::Recipient},
    {"へ", SemanticRole::Recipient}, {"で", SemanticRole::Location},
    {"から", SemanticRole::Location},
};

// ---------------------------------------------------------------- clause ---

const char* tenseKey(STense t) {
  switch (t) {
    case STense::Present: return "present";
    case STense::Past: return "past";
    case STense::Future: return "future";
  }
  return "present";
}

const char* numberKey(SNumber n) {
  return n == SNumber::Plural ? "plural" : "singular";
}

const char* definitenessKey(SDefiniteness d) {
  switch (d) {
    case SDefiniteness::Definite: return "definite";
    case SDefiniteness::Indefinite: return "indefinite";
    case SDefiniteness::Unspecified: return "unspecified";
  }
  return "unspecified";
}

const char* sentenceTypeKey(SentenceType t) {
  switch (t) {
    case SentenceType::Question: return "question";
    case SentenceType::Imperative: return "imperative";
    case SentenceType::Declarative: return "declarative";
  }
  return "declarative";
}

const char* roleKey(SemanticRole r) {
  switch (r) {
    case SemanticRole::Agent: return "agent";
    case SemanticRole::Patient: return "patient";
    case SemanticRole::Recipient: return "recipient";
    case SemanticRole::Location: return "location";
  }
  return "agent";
}

// The graph is role-labeled, so argument order carries no meaning. Sorting
// canonically makes two analyses of the same sentence compare equal however
// the input was scrambled, and keeps the JSON form stable.
void canonicalize(SemanticClause& c) {
  std::stable_sort(c.arguments.begin(), c.arguments.end(),
                   [](const SemanticNP& a, const SemanticNP& b) {
                     return static_cast<int>(a.role) < static_cast<int>(b.role);
                   });
}

// Shared between analysis and realization so the combined translate() result
// dedupes it to one line.
std::string loanWarning(const std::string& gloss, bool ja) {
  return ja ? "「" + gloss + "」は語彙にないため、借用語として音韻史を適用します"
            : "\"" + gloss + "\" is not in the vocabulary, so it is borrowed "
                  "and evolved through the recorded sound changes";
}

void addStep(TranslationResult& r, const char* stage, std::string detail) {
  r.steps.push_back({stage, std::move(detail)});
}

// The same information loss can apply to several phrases; report it once.
void dedupeWarnings(TranslationResult& r) {
  std::vector<std::string> out;
  for (const std::string& w : r.warnings)
    if (std::find(out.begin(), out.end(), w) == out.end()) out.push_back(w);
  r.warnings = std::move(out);
}

void score(TranslationResult& r) {
  dedupeWarnings(r);
  double c = 1.0 - 0.07 * static_cast<double>(r.warnings.size());
  r.confidence = c < 0.2 ? 0.2 : c;
}

}  // namespace

// ------------------------------------------------------------------ json ---

// ------------------------------------------------------------------ kana ---

namespace {

// Base syllables, indexed by katakana codepoint minus U+30A1. Hiragana is the
// same table shifted down by 0x60. Empty entries are unsupported.
const char* kanaSyllable(std::uint32_t cp) {
  if (cp >= 0x3041 && cp <= 0x3096) cp += 0x60;  // hiragana -> katakana
  switch (cp) {
    case 0x30A2: return "a";   case 0x30A4: return "i";
    case 0x30A6: return "ɯ";   case 0x30A8: return "e";
    case 0x30AA: return "o";
    case 0x30AB: return "ka";  case 0x30AD: return "ki";
    case 0x30AF: return "kɯ";  case 0x30B1: return "ke";
    case 0x30B3: return "ko";
    case 0x30AC: return "ga";  case 0x30AE: return "gi";
    case 0x30B0: return "gɯ";  case 0x30B2: return "ge";
    case 0x30B4: return "go";
    case 0x30B5: return "sa";  case 0x30B7: return "ʃi";
    case 0x30B9: return "sɯ";  case 0x30BB: return "se";
    case 0x30BD: return "so";
    case 0x30B6: return "za";  case 0x30B8: return "dʒi";
    case 0x30BA: return "zɯ";  case 0x30BC: return "ze";
    case 0x30BE: return "zo";
    case 0x30BF: return "ta";  case 0x30C1: return "tʃi";
    case 0x30C4: return "tsɯ"; case 0x30C6: return "te";
    case 0x30C8: return "to";
    case 0x30C0: return "da";  case 0x30C2: return "dʒi";
    case 0x30C5: return "zɯ";  case 0x30C7: return "de";
    case 0x30C9: return "do";
    case 0x30CA: return "na";  case 0x30CB: return "ni";
    case 0x30CC: return "nɯ";  case 0x30CD: return "ne";
    case 0x30CE: return "no";
    case 0x30CF: return "ha";  case 0x30D2: return "çi";
    case 0x30D5: return "ɸɯ";  case 0x30D8: return "he";
    case 0x30DB: return "ho";
    case 0x30D0: return "ba";  case 0x30D3: return "bi";
    case 0x30D6: return "bɯ";  case 0x30D9: return "be";
    case 0x30DC: return "bo";
    case 0x30D1: return "pa";  case 0x30D4: return "pi";
    case 0x30D7: return "pɯ";  case 0x30DA: return "pe";
    case 0x30DD: return "po";
    case 0x30DE: return "ma";  case 0x30DF: return "mi";
    case 0x30E0: return "mɯ";  case 0x30E1: return "me";
    case 0x30E2: return "mo";
    case 0x30E4: return "ja";  case 0x30E6: return "jɯ";
    case 0x30E8: return "jo";
    case 0x30E9: return "ɾa";  case 0x30EA: return "ɾi";
    case 0x30EB: return "ɾɯ";  case 0x30EC: return "ɾe";
    case 0x30ED: return "ɾo";
    case 0x30EF: return "wa";  case 0x30F2: return "o";
    case 0x30F3: return "n";
    case 0x30F4: return "bɯ";  // ヴ approximated
    default: return nullptr;
  }
}

// Small ャ/ュ/ョ vowel.
const char* smallYVowel(std::uint32_t cp) {
  if (cp >= 0x3041 && cp <= 0x3096) cp += 0x60;
  switch (cp) {
    case 0x30E3: return "a";
    case 0x30E5: return "ɯ";
    case 0x30E7: return "o";
    default: return nullptr;
  }
}

// Small ァ/ィ/ゥ/ェ/ォ, which loanwords use to write syllables Japanese has no
// kana for: ファ, ティ, チェ, ウォ ...
const char* smallVowel(std::uint32_t cp) {
  if (cp >= 0x3041 && cp <= 0x3096) cp += 0x60;
  switch (cp) {
    case 0x30A1: return "a";
    case 0x30A3: return "i";
    case 0x30A5: return "ɯ";
    case 0x30A7: return "e";
    case 0x30A9: return "o";
    default: return nullptr;
  }
}

// Drops a syllable's final vowel, leaving its onset: フ(ɸɯ) -> ɸ, チ(tʃi) -> tʃ.
std::string syllableOnset(const std::string& syllable) {
  static const char* kVowels[] = {"a", "i", "ɯ", "e", "o"};
  for (const char* v : kVowels) {
    std::string vowel = v;
    if (syllable.size() > vowel.size() && endsWith(syllable, vowel))
      return syllable.substr(0, syllable.size() - vowel.size());
  }
  return syllable;
}

bool isSmallTsu(std::uint32_t cp) { return cp == 0x30C3 || cp == 0x3063; }
bool isLongMark(std::uint32_t cp) { return cp == 0x30FC; }

}  // namespace

std::string kanaToIpa(const std::string& text) {
  // Decode to codepoints first.
  std::vector<std::uint32_t> cps;
  for (std::size_t i = 0; i < text.size();) {
    std::size_t n = utf8Len(static_cast<unsigned char>(text[i]));
    cps.push_back(utf8At(text, i, n));
    i += n;
  }

  std::string out;
  bool geminate = false;
  for (std::size_t i = 0; i < cps.size(); ++i) {
    if (isSmallTsu(cps[i])) {
      geminate = true;
      continue;
    }
    if (isLongMark(cps[i])) {
      if (out.empty()) return {};
      out += "ː";
      continue;
    }
    const char* syl = kanaSyllable(cps[i]);
    if (!syl) return {};  // not (convertible) kana
    std::string s = syl;

    // Japanese writes long vowels as おう/うう/おお: こう is /koː/, not /koɯ/.
    if ((cps[i] == 0x30A6 || cps[i] == 0x3046) &&                 // う
        (endsWith(out, "o") || endsWith(out, "ɯ"))) {
      out += "ː";
      continue;
    }
    if ((cps[i] == 0x30AA || cps[i] == 0x304A) && endsWith(out, "o")) {  // お
      out += "ː";
      continue;
    }
    if ((cps[i] == 0x30A4 || cps[i] == 0x3044) && endsWith(out, "i")) {  // い
      out += "ː";
      continue;
    }

    // Palatalized combination: consonant-i + small y-kana.
    if (i + 1 < cps.size()) {
      if (const char* v = smallYVowel(cps[i + 1])) {
        if (s.size() >= 2 && s.compare(s.size() - 1, 1, "i") == 0) {
          std::string onset = s.substr(0, s.size() - 1);
          // ʃ/tʃ/dʒ/ç are already palatal: no extra j.
          bool palatal = onset == "ʃ" || onset == "tʃ" || onset == "dʒ" ||
                         onset == "ç";
          s = onset + (palatal ? "" : "j") + v;
          ++i;
        } else {
          // デュ/テュ/フュ: a palatal glide on a syllable that is not -i.
          s = syllableOnset(s) + "j" + v;
          ++i;
        }
      } else if (const char* sv = smallVowel(cps[i + 1])) {
        // ファ/ティ/チェ/ウォ: keep the onset, take the small vowel. ウ has no
        // onset of its own and behaves as /w/ here.
        std::string onset = (s == "ɯ") ? "w" : syllableOnset(s);
        s = onset + sv;
        ++i;
      }
    }

    if (geminate) {
      // Double the first consonant of this syllable (skip before vowels).
      std::size_t firstChar = utf8Len(static_cast<unsigned char>(s[0]));
      std::string first = s.substr(0, firstChar);
      if (first != "a" && first != "i" && first != "e" && first != "o" &&
          first != "ɯ") {
        out += first;
      }
      geminate = false;
    }
    out += s;
  }
  return out;
}

// ------------------------------------------------------------------ loans ---

namespace {

// One recorded change of a nativized loanword.
struct LoanStep {
  Generation gen = 0;
  RuleId rule = kNoRule;
  PhonemicForm result;
};

// Evolves an out-of-inventory word through the sound-change history recorded
// for `state`'s lineage — the same rules, in adoption order, that shaped the
// rest of the vocabulary. This is a fresh simulation of just this word: the
// existing project is left untouched, and the result is deterministic.
std::vector<LoanStep> nativizeLoan(const SimulationResult& r,
                                   const PhonemicForm& form, float frequency,
                                   LanguageStateId state) {
  // A loanword's position on each rule's S-curve, from its frequency: the
  // engine ranks eligible words by frequency, so 1-f is the deterministic
  // stand-in for that rank.
  const double threshold =
      std::max(0.0, std::min(1.0, 1.0 - static_cast<double>(frequency)));

  struct Adoption {
    Generation gen;
    RuleId rule;
  };
  std::vector<Adoption> adoptions;

  for (EventId id : r.eventsFor(state.language)) {
    const EvolutionEvent& e = r.events[id];
    if (e.type != EventType::SoundChange || e.rule == kNoRule ||
        e.rule >= r.rules.size()) {
      continue;
    }
    const SoundChangeRule& rule = r.rules[e.rule];
    if (rule.startGen > state.generation) continue;

    // Rules retire at the END of the endGen step (after adoption), so the
    // last adopting generation is endGen itself. They also die at language
    // splits (children restart with no active rules), so an ancestor's rule
    // stops at the ancestor's last simulated step, endGen - 1. Adoption is
    // monotone, so check the cap first.
    Generation cap = std::min(
        state.generation, rule.endGen > 0 ? rule.endGen : state.generation);
    if (const LanguageNode* owner = r.node(e.language)) {
      if (owner->endGen > 0) cap = std::min(cap, owner->endGen - 1);
    }
    if (cap < rule.startGen) continue;
    if (rule.diffusion.adoptionAt(cap - rule.startGen) < threshold) continue;

    Generation lo = rule.startGen, hi = cap;
    while (lo < hi) {  // first generation the S-curve reaches the threshold
      Generation mid = lo + (hi - lo) / 2;
      if (rule.diffusion.adoptionAt(mid - rule.startGen) >= threshold) {
        hi = mid;
      } else {
        lo = mid + 1;
      }
    }
    adoptions.push_back({lo, e.rule});
  }

  std::stable_sort(adoptions.begin(), adoptions.end(),
                   [](const Adoption& a, const Adoption& b) {
                     if (a.gen != b.gen) return a.gen < b.gen;
                     return a.rule < b.rule;
                   });

  std::vector<LoanStep> steps;
  PhonemicForm cur = form;
  for (const Adoption& a : adoptions) {
    RuleApplication app = applyRule(cur, r.rules[a.rule]);
    if (!app.changed) continue;  // bled by an earlier change
    cur = app.result;
    steps.push_back({a.gen, a.rule, cur});
  }
  return steps;
}

}  // namespace

std::string clauseToJson(const SemanticClause& clause) {
  json j;
  j["predicate"] = clause.predicate;
  j["tense"] = tenseKey(clause.tense);
  j["negated"] = clause.negated;
  j["type"] = sentenceTypeKey(clause.type);
  json args = json::array();
  for (const SemanticNP& np : clause.arguments) {
    json a;
    a["role"] = roleKey(np.role);
    a["concept"] = np.conceptId;
    a["number"] = numberKey(np.number);
    a["definiteness"] = definitenessKey(np.definiteness);
    if (!np.modifiers.empty()) {
      json mods = json::array();
      for (MeaningId m : np.modifiers) mods.push_back(m);
      a["modifiers"] = std::move(mods);
    }
    if (np.conceptId == 0 &&
        (!np.loanForm.empty() || !np.loanGloss.empty())) {
      a["gloss"] = np.loanGloss;
      a["ipa"] = np.loanForm.empty() ? "" : formToString(np.loanForm);
    }
    args.push_back(std::move(a));
  }
  j["arguments"] = std::move(args);
  return j.dump(2);
}

bool clauseFromJson(const std::string& text, SemanticClause& out,
                    std::string& error) {
  json j = json::parse(text, nullptr, false);
  if (j.is_discarded() || !j.is_object()) {
    error = "semantic graph is not a JSON object";
    return false;
  }
  SemanticClause c;
  if (!j.contains("predicate") || !j["predicate"].is_number_unsigned()) {
    error = "semantic graph has no numeric \"predicate\" concept id";
    return false;
  }
  c.predicate = j["predicate"].get<MeaningId>();

  const std::string tense = j.value("tense", std::string("present"));
  if (tense == "past") c.tense = STense::Past;
  else if (tense == "future") c.tense = STense::Future;
  else c.tense = STense::Present;

  c.negated = j.value("negated", false);

  const std::string type = j.value("type", std::string("declarative"));
  if (type == "question") c.type = SentenceType::Question;
  else if (type == "imperative") c.type = SentenceType::Imperative;
  else c.type = SentenceType::Declarative;

  if (j.contains("arguments") && j["arguments"].is_array()) {
    for (const auto& a : j["arguments"]) {
      if (!a.is_object() || !a.contains("concept")) continue;
      SemanticNP np;
      np.conceptId = a["concept"].get<MeaningId>();
      if (np.conceptId == 0) {
        // A loanword: needs a pronunciation the engine can parse. Suprasegmental
        // marks the analyzer may emit despite instructions are stripped first.
        np.loanGloss = a.value("gloss", std::string());
        std::string ipa = a.value("ipa", std::string());
        static const char* kStrip[] = {"\u02C8", "\u02CC", ".", "/", "[", "]",
                                       " ", "\u2011", "-"};
        for (const char* mark : kStrip) {
          std::string m = mark;
          for (std::size_t pos = ipa.find(m); pos != std::string::npos;
               pos = ipa.find(m, pos)) {
            ipa.erase(pos, m.size());
          }
        }
        if (auto parsed = parseForm(ipa); parsed && !parsed->empty()) {
          np.loanForm = *parsed;
        } else if (np.loanGloss.empty()) {
          continue;  // nothing to even report
        }
        // An unparseable pronunciation keeps the gloss: realization reports
        // the omission instead of silently dropping the word (PRD 31).
      }
      if (a.contains("modifiers") && a["modifiers"].is_array()) {
        for (const auto& m : a["modifiers"])
          if (m.is_number_unsigned()) np.modifiers.push_back(m.get<MeaningId>());
      }
      const std::string role = a.value("role", std::string("agent"));
      if (role == "patient") np.role = SemanticRole::Patient;
      else if (role == "recipient") np.role = SemanticRole::Recipient;
      else if (role == "location") np.role = SemanticRole::Location;
      else np.role = SemanticRole::Agent;
      np.number = a.value("number", std::string("singular")) == "plural"
                      ? SNumber::Plural
                      : SNumber::Singular;
      const std::string def = a.value("definiteness", std::string("unspecified"));
      if (def == "definite") np.definiteness = SDefiniteness::Definite;
      else if (def == "indefinite") np.definiteness = SDefiniteness::Indefinite;
      else np.definiteness = SDefiniteness::Unspecified;
      c.arguments.push_back(np);
    }
  }
  canonicalize(c);
  out = std::move(c);
  return true;
}

// ------------------------------------------------------------- inventory ---

std::vector<TranslationEngine::ConceptInfo> TranslationEngine::conceptInventory(
    LanguageStateId state) const {
  std::vector<ConceptInfo> out;
  StateView s;
  std::string error;
  if (!makeState(result_, state, s, error)) return out;
  for (const LexicalEntry& e : s.vocabulary()) {
    if (lang::concepts::isMarker(e.meaning)) continue;
    out.push_back({e.meaning, e.gloss, e.wordClass});
  }
  return out;
}

std::string describeClause(const SemanticClause& clause,
                           const std::vector<TranslationEngine::ConceptInfo>& v,
                           DescLang lang) {
  auto gloss = [&](MeaningId m) -> std::string {
    for (const auto& c : v)
      if (c.id == m) return c.gloss;
    return "#" + std::to_string(m);
  };
  const bool ja = lang == DescLang::Japanese;
  std::string out;

  auto roleLabel = [&](SemanticRole r) -> const char* {
    switch (r) {
      case SemanticRole::Agent: return ja ? "動作主" : "agent";
      case SemanticRole::Patient: return ja ? "対象" : "patient";
      case SemanticRole::Recipient: return ja ? "受け手" : "recipient";
      case SemanticRole::Location: return ja ? "場所" : "location";
    }
    return "?";
  };

  out += ja ? "述語: " : "predicate: ";
  out += gloss(clause.predicate);
  switch (clause.tense) {
    case STense::Past: out += ja ? "(過去)" : " (past)"; break;
    case STense::Future: out += ja ? "(未来)" : " (future)"; break;
    case STense::Present: break;
  }
  if (clause.negated) out += ja ? "(否定)" : " (negated)";

  for (const SemanticNP& np : clause.arguments) {
    out += ja ? " / " : "; ";
    out += roleLabel(np.role);
    out += ": ";
    if (np.conceptId == 0 && !np.loanGloss.empty()) {
      out += np.loanGloss;
      out += ja ? "(借用)" : " (borrowed)";
    } else {
      out += gloss(np.conceptId);
    }
    for (MeaningId m : np.modifiers) {
      out += ja ? "＋" : " + ";
      out += gloss(m);
    }
    if (np.number == SNumber::Plural) out += ja ? "(複数)" : " (plural)";
    if (np.definiteness == SDefiniteness::Definite)
      out += ja ? "(定)" : " (definite)";
    else if (np.definiteness == SDefiniteness::Indefinite)
      out += ja ? "(不定)" : " (indefinite)";
  }
  if (clause.type == SentenceType::Question) out += ja ? " / 疑問文" : "; question";
  if (clause.type == SentenceType::Imperative)
    out += ja ? " / 命令文" : "; imperative";
  return out;
}

// ---------------------------------------------------------------- analyze ---

namespace {

// Dictionary of the language's *glosses*: how a human writes the meaning.
Dict buildGlossDict(const StateView& s, bool japanese) {
  Dict d;
  if (japanese) {
    for (const JaParticle& p : kJapaneseParticles) {
      Tok t;
      t.known = true;
      t.isFunction = true;
      t.attachesLeft = true;
      t.roleKnown = true;
      t.role = p.role;
      d.add(p.surface, t);
    }
    {
      Tok t;
      t.known = true;
      t.isFunction = true;
      t.attachesLeft = true;
      t.plural = true;
      d.add("たち", t);
      d.add("達", t);
    }
    {
      Tok t;
      t.known = true;
      t.isFunction = true;
      t.question = true;
      t.chunkFinalOnly = true;
      d.add("か", t);
    }
  } else {
    addEnglishFunctionWords(d);
  }

  for (const LexicalEntry& e : s.vocabulary()) {
    if (lang::concepts::isMarker(e.meaning)) continue;
    // Conjugated forms first: 食べました must resolve to 食べる, not to a
    // shorter accidental match inside it.
    if (japanese) {
      const JaInflection infl = japaneseInflection(e.meaning);
      if (infl != JaInflection::None) {
        for (const JaForm& f : japaneseForms(e.gloss, infl)) {
          Tok t = contentTok(e.meaning, e.wordClass);
          t.past = f.past;
          t.negated = f.negated;
          d.add(f.surface, std::move(t));
        }
      }
    }
    d.add(japanese ? e.gloss : lowerAscii(e.gloss),
          contentTok(e.meaning, e.wordClass));
  }
  d.sortLongestFirst();
  return d;
}

// Dictionary of the language's *forms*: how the language actually sounds at
// this generation. Used to read a generated language back (PRD 57).
Dict buildFormDict(const StateView& s) {
  Dict d;
  for (const LexicalEntry& e : s.vocabulary()) {
    if (lang::concepts::isMarker(e.meaning)) continue;
    std::string f = s.text(e.meaning);
    if (f.empty()) continue;
    d.add(f, contentTok(e.meaning, e.wordClass));
  }
  d.sortLongestFirst();
  return d;
}

// Suffixes a surface word may carry at this generation, longest first.
struct Suffix {
  std::string text;
  bool plural = false;
  bool past = false;
  bool negated = false;
  bool roleKnown = false;
  SemanticRole role = SemanticRole::Agent;
};

std::vector<Suffix> buildSuffixes(const StateView& s) {
  std::vector<Suffix> out;
  const Paradigm* p = s.paradigm(0);
  if (p) {
    for (GCase c : s.grammar->caseSystem.cases) {
      std::string e = formToString(p->endings[static_cast<std::size_t>(c)]);
      if (e.empty()) continue;
      Suffix sfx;
      sfx.text = e;
      sfx.roleKnown = true;
      switch (c) {
        case GCase::Nominative: sfx.role = SemanticRole::Agent; break;
        case GCase::Accusative: sfx.role = SemanticRole::Patient; break;
        case GCase::Dative: sfx.role = SemanticRole::Recipient; break;
        case GCase::Locative:
        case GCase::Ablative: sfx.role = SemanticRole::Location; break;
        default: sfx.roleKnown = false; break;
      }
      out.push_back(std::move(sfx));
    }
  }
  auto marker = [&](MeaningId m, void (*set)(Suffix&)) {
    std::string t = markerText(s, m);
    if (t.empty()) return;
    Suffix sfx;
    sfx.text = t;
    set(sfx);
    out.push_back(std::move(sfx));
  };
  marker(lang::concepts::kPluralMarker, [](Suffix& x) { x.plural = true; });
  marker(lang::concepts::kPastMarker, [](Suffix& x) { x.past = true; });
  marker(lang::concepts::kNegationMarker, [](Suffix& x) { x.negated = true; });

  std::stable_sort(out.begin(), out.end(), [](const Suffix& a, const Suffix& b) {
    if (a.text.size() != b.text.size()) return a.text.size() > b.text.size();
    return a.text < b.text;
  });
  return out;
}

// Tokenizes by longest dictionary match. Handles both space-separated input
// and scripts written without spaces.
std::vector<Tok> tokenize(const std::string& input, const Dict& d,
                          bool& sawQuestion) {
  std::vector<Tok> out;
  std::vector<std::string> chunks = splitWhitespace(input);
  for (std::string& raw : chunks) {
    std::string chunk = stripPunct(raw, sawQuestion);
    std::size_t pos = 0;
    std::string unknown;
    while (pos < chunk.size()) {
      const Tok* hit = nullptr;
      std::size_t n = d.matchAt(chunk, pos, &hit);
      if (n > 0 && hit) {
        if (!unknown.empty()) {
          Tok u;
          u.text = unknown;
          u.loanForm = loanFormFor(unknown);
          u.loanGloss = unknown;
          out.push_back(std::move(u));
          unknown.clear();
        }
        out.push_back(*hit);
        pos += n;
      } else {
        std::size_t step = utf8Len(static_cast<unsigned char>(chunk[pos]));
        unknown.append(chunk, pos, step);
        pos += step;
      }
    }
    if (!unknown.empty()) {
      Tok u;
      u.text = unknown;
      u.loanForm = loanFormFor(unknown);
      u.loanGloss = unknown;
      out.push_back(std::move(u));
    }
  }
  return out;
}

// Space-separated tokens with English morphology applied to unknown words.
std::vector<Tok> tokenizeEnglish(const std::string& input, const Dict& d,
                                 bool& sawQuestion) {
  std::vector<Tok> out;
  for (std::string& raw : splitWhitespace(input)) {
    std::string w = lowerAscii(stripPunct(raw, sawQuestion));
    if (w.empty()) continue;
    if (const Tok* hit = d.find(w)) {
      out.push_back(*hit);
      continue;
    }
    bool matched = false;
    for (const Irregular& ir : kEnglishIrregulars) {
      if (w != ir.surface) continue;
      if (const Tok* base = d.find(ir.base)) {
        Tok t = *base;
        t.past = ir.past;
        t.plural = ir.plural;
        out.push_back(std::move(t));
        matched = true;
      }
      break;
    }
    if (matched) continue;

    // Regular morphology: -ed (past), -s (plural or 3sg), -ing (ignored).
    struct Trial { const char* suffix; bool past; bool plural; };
    static const Trial kTrials[] = {
        {"ed", true, false}, {"d", true, false}, {"es", false, true},
        {"s", false, true},  {"ing", false, false}};
    for (const Trial& t : kTrials) {
      std::string sfx = t.suffix;
      if (!endsWith(w, sfx) || w.size() <= sfx.size()) continue;
      std::string stem = w.substr(0, w.size() - sfx.size());
      const Tok* base = d.find(stem);
      if (!base && !stem.empty() && stem.back() == 'i')
        base = d.find(stem.substr(0, stem.size() - 1) + "y");
      if (!base) continue;
      Tok tok = *base;
      if (t.past) tok.past = true;
      if (t.plural && base->wordClass != WordClass::Verb) tok.plural = true;
      out.push_back(std::move(tok));
      matched = true;
      break;
    }
    if (matched) continue;

    Tok u;
    u.text = w;
    u.loanForm = loanFormFor(w);
    u.loanGloss = w;
    out.push_back(std::move(u));
  }
  return out;
}

// Reads a surface string of the language itself, peeling the same affixes the
// realizer attaches.
std::vector<Tok> tokenizeForms(const std::string& input, const StateView& s,
                               const Dict& forms,
                               const std::vector<Suffix>& suffixes,
                               bool& sawQuestion) {
  const std::string def = articleText(s, true);
  const std::string indef = articleText(s, false);
  const std::string question = markerText(s, lang::concepts::kQuestionMarker);

  std::vector<Tok> out;
  for (std::string& raw : splitWhitespace(input)) {
    std::string w = stripPunct(raw, sawQuestion);
    if (w.empty()) continue;

    if (!question.empty() && w == question) {
      sawQuestion = true;
      continue;
    }
    if (!def.empty() && w == def && hasDefinite(*s.grammar)) {
      Tok t;
      t.known = true;
      t.isFunction = true;
      t.definiteness = SDefiniteness::Definite;
      t.text = w;
      out.push_back(std::move(t));
      continue;
    }
    if (!indef.empty() && w == indef && hasIndefinite(*s.grammar)) {
      Tok t;
      t.known = true;
      t.isFunction = true;
      t.definiteness = SDefiniteness::Indefinite;
      t.text = w;
      out.push_back(std::move(t));
      continue;
    }

    Tok acc;
    acc.text = w;
    std::string stem = w;
    while (!forms.find(stem)) {
      bool stripped = false;
      for (const Suffix& sfx : suffixes) {
        if (sfx.text.size() >= stem.size()) continue;
        if (!endsWith(stem, sfx.text)) continue;
        stem.erase(stem.size() - sfx.text.size());
        if (sfx.plural) acc.plural = true;
        if (sfx.past) acc.past = true;
        if (sfx.negated) acc.negated = true;
        if (sfx.roleKnown) {
          acc.roleKnown = true;
          acc.role = sfx.role;
        }
        stripped = true;
        break;
      }
      if (!stripped) break;
    }
    if (const Tok* base = forms.find(stem)) {
      acc.known = true;
      acc.meaning = base->meaning;
      acc.wordClass = base->wordClass;
    }
    out.push_back(std::move(acc));
  }
  return out;
}

int knownContentCount(const std::vector<Tok>& toks) {
  int n = 0;
  for (const Tok& t : toks)
    if (t.known && !t.isFunction) ++n;
  return n;
}

// Folds tokens into a clause. Roles marked on the input win; the rest are
// assigned by the source language's word order.
SemanticClause foldClause(const std::vector<Tok>& toks, WordOrder order,
                          bool sawQuestion, std::vector<std::string>& warnings,
                          bool japanese, bool unsegmentedScript) {
  SemanticClause clause;
  bool haveVerb = false;
  bool pendingRoleKnown = false;
  SemanticRole pendingRole = SemanticRole::Agent;
  SDefiniteness pendingDef = SDefiniteness::Unspecified;
  std::vector<MeaningId> pendingModifiers;

  struct Pending {
    SemanticNP np;
    bool roleKnown = false;
  };
  std::vector<Pending> nps;
  bool previousTokenMadeNp = false;

  for (std::size_t ti = 0; ti < toks.size(); ++ti) {
    const Tok& t = toks[ti];
    if (!t.known) {
      // Without word boundaries, an unknown run could be any part of
      // speech, so a loan needs nominal evidence: a following case particle
      // or plural marker. Guessing "noun" would silently reshape the clause.
      const bool nominalEvidence =
          !unsegmentedScript ||
          (ti + 1 < toks.size() && toks[ti + 1].attachesLeft);
      if (!t.loanForm.empty() && nominalEvidence) {
        // Borrowed noun: gets a role and evolves like any word (see
        // nativizeLoan). The realizer explains what happened.
        Pending p;
        p.np.conceptId = 0;
        p.np.loanForm = t.loanForm;
        p.np.loanGloss = t.loanGloss;
        p.np.modifiers = std::move(pendingModifiers);
        pendingModifiers.clear();
        p.np.definiteness = pendingDef;
        pendingDef = SDefiniteness::Unspecified;
        if (pendingRoleKnown) {
          p.np.role = pendingRole;
          p.roleKnown = true;
          pendingRoleKnown = false;
        }
        nps.push_back(std::move(p));
        previousTokenMadeNp = true;
      } else if (!t.text.empty()) {
        warnings.push_back((japanese ? "未知の語: " : "unrecognized word: ") +
                           t.text);
      }
      previousTokenMadeNp = false;
      continue;
    }
    if (t.question) clause.type = SentenceType::Question;
    if (t.past) clause.tense = STense::Past;
    if (t.future) clause.tense = STense::Future;
    if (t.negated) clause.negated = true;

    if (t.isFunction) {
      if (t.attachesLeft) {
        // Japanese particles and たち modify the phrase just built.
        if (!previousTokenMadeNp) {
          warnings.push_back(
              japanese ? "助詞「" + t.text + "」が係る名詞がありません"
                       : "particle \"" + t.text +
                             "\" has no noun phrase to attach to");
        } else if (!nps.empty()) {
          if (t.roleKnown) {
            nps.back().np.role = t.role;
            nps.back().roleKnown = true;
          }
          if (t.plural) nps.back().np.number = SNumber::Plural;
        }
      } else {
        if (t.roleKnown) {
          pendingRoleKnown = true;
          pendingRole = t.role;
        }
        if (t.definiteness != SDefiniteness::Unspecified)
          pendingDef = t.definiteness;
      }
      continue;
    }

    if (t.wordClass == WordClass::Verb) {
      if (haveVerb) {
        warnings.push_back(japanese
                               ? "複数の動詞のうち最初のものだけを解析しました"
                               : "only the first verb of the input was analyzed");
        continue;
      }
      clause.predicate = t.meaning;
      haveVerb = true;
      previousTokenMadeNp = false;
      continue;
    }
    if (t.wordClass == WordClass::Adjective) {
      // Both languages put the adjective before its noun; hold it until the
      // phrase arrives.
      pendingModifiers.push_back(t.meaning);
      previousTokenMadeNp = false;
      continue;
    }
    if (t.wordClass == WordClass::Adverb) {
      warnings.push_back(
          japanese ? "副詞はこの意味グラフでは表現されません: " + t.text
                   : "adverbs are not represented in the semantic graph: " +
                         t.text);
      continue;
    }

    Pending p;
    p.np.conceptId = t.meaning;
    p.np.modifiers = std::move(pendingModifiers);
    pendingModifiers.clear();
    if (t.plural) p.np.number = SNumber::Plural;
    p.np.definiteness =
        t.definiteness != SDefiniteness::Unspecified ? t.definiteness : pendingDef;
    pendingDef = SDefiniteness::Unspecified;
    if (t.roleKnown) {
      p.np.role = t.role;
      p.roleKnown = true;
    } else if (pendingRoleKnown) {
      p.np.role = pendingRole;
      p.roleKnown = true;
      pendingRoleKnown = false;
    }
    nps.push_back(std::move(p));
    previousTokenMadeNp = true;
  }

  if (!pendingModifiers.empty()) {
    warnings.push_back(japanese
                           ? "修飾語が係る名詞がありません"
                           : "a modifier has no noun phrase to attach to");
  }
  if (sawQuestion) clause.type = SentenceType::Question;

  // Unmarked phrases take the next free role in the language's canonical
  // order — this is where word order carries meaning (PRD 24).
  std::vector<SemanticRole> free = positionalRoles(order);
  for (const Pending& p : nps)
    if (p.roleKnown)
      free.erase(std::remove(free.begin(), free.end(), p.np.role), free.end());
  std::size_t next = 0;
  for (Pending& p : nps) {
    if (!p.roleKnown) {
      if (next < free.size()) p.np.role = free[next++];
      else p.np.role = SemanticRole::Location;
    }
    clause.arguments.push_back(p.np);
  }
  canonicalize(clause);
  return clause;
}

}  // namespace

TranslationResult TranslationEngine::analyze(LanguageStateId source,
                                             const std::string& input) const {
  TranslationResult r;
  StateView s;
  if (!makeState(result_, source, s, r.error)) return r;

  const bool ja = result_.config.descLanguage == DescLang::Japanese;
  // The bundled sources gloss either in English or in Japanese; the script of
  // the glosses tells us which analyzer applies.
  bool japaneseGlosses = false;
  for (const LexicalEntry& e : s.vocabulary()) {
    if (lang::concepts::isMarker(e.meaning)) continue;
    japaneseGlosses = !isAsciiOnly(e.gloss);
    break;
  }

  if (input.find_first_not_of(" \t\r\n") == std::string::npos) {
    r.error = ja ? "入力が空です" : "input is empty";
    return r;
  }

  addStep(r, "input",
          (ja ? std::string("原文: ") : std::string("source text: ")) + input);

  // Path 1: the language's own glosses (how a human writes the meaning).
  bool q1 = false;
  Dict glosses = buildGlossDict(s, japaneseGlosses);
  std::vector<Tok> byGloss = japaneseGlosses
                                 ? tokenize(input, glosses, q1)
                                 : tokenizeEnglish(input, glosses, q1);

  // Path 2: the language's own surface forms at this generation (reading a
  // generated language back — the realizer run in reverse, PRD 57).
  bool q2 = false;
  Dict forms = buildFormDict(s);
  std::vector<Suffix> suffixes = buildSuffixes(s);
  std::vector<Tok> byForm = tokenizeForms(input, s, forms, suffixes, q2);

  const bool useForms = knownContentCount(byForm) > knownContentCount(byGloss);
  const std::vector<Tok>& toks = useForms ? byForm : byGloss;
  const bool sawQuestion = useForms ? q2 : q1;

  addStep(r, "analysis",
          ja ? (useForms ? "生成された言語の語形として解析しました"
                         : "語義（見出し語）として解析しました")
             : (useForms ? "parsed as surface forms of the generated language"
                         : "parsed against the language's glosses"));

  SemanticClause clause =
      foldClause(toks, s.grammar->wordOrder, sawQuestion, r.warnings, ja,
                 japaneseGlosses && !useForms);

  if (clause.predicate == 0) {
    r.error = ja ? "述語となる動詞が見つかりませんでした"
                 : "no verb was found, so there is no predicate to translate";
    std::string unknowns;
    for (const std::string& w : r.warnings) {
      const std::string jaPrefix = "未知の語: ";
      const std::string enPrefix = "unrecognized word: ";
      std::string word;
      if (w.rfind(jaPrefix, 0) == 0) word = w.substr(jaPrefix.size());
      else if (w.rfind(enPrefix, 0) == 0) word = w.substr(enPrefix.size());
      if (word.empty()) continue;
      if (!unknowns.empty()) unknowns += ja ? "、" : ", ";
      unknowns += word;
    }
    if (!unknowns.empty()) {
      r.error += ja ? "（未知の語: " + unknowns +
                          " — 動詞は借用できないため、語彙にある動詞で言い換えてください）"
                    : " (unknown words: " + unknowns +
                          " — verbs cannot be borrowed; rephrase with a verb "
                          "from the vocabulary)";
    }
    return r;
  }

  for (const SemanticNP& np : clause.arguments) {
    if (np.conceptId == 0 && !np.loanForm.empty()) {
      r.warnings.push_back(loanWarning(
          np.loanGloss.empty() ? formToString(np.loanForm) : np.loanGloss,
          ja));
    }
  }

  r.semantics = clause;
  r.meaningText = describeClause(clause, conceptInventory(source),
                                 result_.config.descLanguage);
  addStep(r, "semantics", r.meaningText);
  r.ok = true;
  score(r);
  return r;
}

// ---------------------------------------------------------------- realize ---

TranslationResult TranslationEngine::realize(const SemanticClause& clause,
                                             LanguageStateId target) const {
  TranslationResult r;
  r.semantics = clause;
  StateView t;
  if (!makeState(result_, target, t, r.error)) return r;

  const DescLang dl = result_.config.descLanguage;
  const bool ja = dl == DescLang::Japanese;
  const Grammar& g = *t.grammar;

  r.meaningText = describeClause(clause, conceptInventory(target), dl);

  if (t.node && target.generation > t.node->endGen) {
    r.warnings.push_back(
        ja ? t.languageName() + "は第" + std::to_string(t.node->endGen) +
                 "世代で分岐したため、これはその最終状態です"
           : t.languageName() + " split at generation " +
                 std::to_string(t.node->endGen) +
                 ", so this is its final state, not generation " +
                 std::to_string(target.generation));
  }

  addStep(r, "target",
          ja ? t.languageName() + " 第" + std::to_string(target.generation) +
                   "世代（語順 " + wordOrderName(g.wordOrder) + "、格 " +
                   std::to_string(g.caseSystem.cases.size()) + "、冠詞 " +
                   articleSystemName(g.articleSystem, dl) + "）"
             : t.languageName() + " at generation " +
                   std::to_string(target.generation) + " (word order " +
                   wordOrderName(g.wordOrder) + ", " +
                   std::to_string(g.caseSystem.cases.size()) + " cases, " +
                   articleSystemName(g.articleSystem, dl) + ")");

  struct Piece {
    std::string surface;
    std::string gloss;
  };
  std::vector<Piece> pieces;
  std::string lexicalTrace;
  std::string morphTrace;

  auto conceptGloss = [&](MeaningId m) -> std::string {
    const LexicalEntry* e = t.entry(m);
    return e ? e->gloss : ("#" + std::to_string(m));
  };

  auto realizeNoun = [&](const SemanticNP& np) {
    std::string stem;
    std::string glossBase;
    bool loan = false;
    if (np.conceptId == 0 && np.loanForm.empty()) {
      if (!np.loanGloss.empty()) {
        r.warnings.push_back(
            ja ? "「" + np.loanGloss +
                     "」の発音（IPA）を解釈できなかったため、訳に含められませんでした"
               : "\"" + np.loanGloss + "\" could not be included: its "
                     "pronunciation could not be interpreted");
      }
      return;
    }
    if (np.conceptId == 0 && !np.loanForm.empty()) {
      // Out-of-inventory word: borrow it and run the recorded sound-change
      // history over it — a fresh, deterministic simulation of just this
      // word that leaves the project untouched.
      loan = true;
      glossBase = np.loanGloss.empty() ? formToString(np.loanForm)
                                       : np.loanGloss;
      std::vector<LoanStep> chain =
          nativizeLoan(*t.result, np.loanForm, 0.5f, target);
      const PhonemicForm& finalForm =
          chain.empty() ? np.loanForm : chain.back().result;
      stem = formToString(finalForm);

      std::string trace = formToString(np.loanForm);
      for (const LoanStep& step : chain) {
        trace += " -> " + formToString(step.result) + " (";
        trace += ja ? "第" + std::to_string(step.gen) + "世代"
                    : "gen " + std::to_string(step.gen);
        trace += ")";
      }
      addStep(r, "loan",
              ja ? "「" + glossBase + "」は語彙にないため借用語として" +
                       std::to_string(chain.size()) +
                       "件の音変化を適用: " + trace
                 : "\"" + glossBase + "\" is not in the vocabulary; " +
                       "borrowed and run through " +
                       std::to_string(chain.size()) +
                       " recorded sound changes: " + trace);
      r.warnings.push_back(loanWarning(glossBase, ja));
    } else {
      stem = t.text(np.conceptId);
      glossBase = conceptGloss(np.conceptId);
    }
    if (stem.empty()) {
      r.warnings.push_back(
          ja ? "概念 " + conceptGloss(np.conceptId) + " はこの世代の語彙にありません"
             : "concept \"" + conceptGloss(np.conceptId) +
                   "\" has no form in this language at this generation");
      return;
    }
    if (!lexicalTrace.empty()) lexicalTrace += ", ";
    lexicalTrace += glossBase + " -> " + stem;

    // Pronouns are inherently definite: no natural language puts an article
    // on "I", so definiteness on a pronoun is silently absorbed.
    const LexicalEntry* lex = loan ? nullptr : t.entry(np.conceptId);
    const bool pronoun = lex && lex->wordClass == WordClass::Pronoun;

    // Article: only if the grammar has one at this generation.
    if (pronoun) {
      // nothing to mark
    } else if (np.definiteness == SDefiniteness::Definite) {
      if (hasDefinite(g)) {
        std::string art = articleText(t, true);
        if (!art.empty()) pieces.push_back({art, "DEF"});
      } else {
        r.warnings.push_back(
            ja ? "この世代には定冠詞がないため「定」の情報は表現されません"
               : "no definite article exists at this generation, so "
                 "definiteness is not expressed");
      }
    } else if (np.definiteness == SDefiniteness::Indefinite) {
      if (hasIndefinite(g)) {
        std::string art = articleText(t, false);
        if (!art.empty()) pieces.push_back({art, "INDEF"});
      } else {
        r.warnings.push_back(
            ja ? "この世代には不定冠詞がないため「不定」の情報は表現されません"
               : "no indefinite article exists at this generation, so "
                 "indefiniteness is not expressed");
      }
    }

    for (MeaningId m : np.modifiers) {
      const std::string modifier = t.text(m);
      if (modifier.empty()) {
        r.warnings.push_back(
            ja ? "修飾語 " + conceptGloss(m) + " はこの世代の語彙にありません"
               : "modifier \"" + conceptGloss(m) +
                     "\" has no form in this language at this generation");
        continue;
      }
      pieces.push_back({modifier, conceptGloss(m)});
      if (!lexicalTrace.empty()) lexicalTrace += ", ";
      lexicalTrace += conceptGloss(m) + " -> " + modifier;
    }

    std::string word = stem;
    std::string gloss = glossBase;

    if (np.number == SNumber::Plural) {
      std::string pl = markerText(t, lang::concepts::kPluralMarker);
      if (pl.empty()) {
        r.warnings.push_back(ja ? "複数標識が失われているため数は表現されません"
                                : "the plural marker has been lost, so number "
                                  "is not expressed");
      } else {
        word += pl;
        gloss += "-PL";
        if (!morphTrace.empty()) morphTrace += "; ";
        morphTrace += stem + " + " + pl + " (PL)";
      }
    }

    const GCase c = caseFor(np.role);
    if (g.caseSystem.hasCase(c)) {
      const Paradigm* p = t.paradigm(lex ? lex->declensionClass : 0);
      std::string ending =
          p ? formToString(p->endings[static_cast<std::size_t>(c)]) : "";
      if (!ending.empty()) {
        word += ending;
        if (!morphTrace.empty()) morphTrace += "; ";
        morphTrace += stem + " + " + ending + " (" + caseTag(c) + ")";
      }
      gloss += std::string("-") + caseTag(c);
    } else if (np.role != SemanticRole::Agent) {
      r.warnings.push_back(
          ja ? std::string("この世代には") + caseName(c, dl) +
                   "がないため、役割は語順に依存します"
             : std::string("there is no ") + caseName(c, dl) +
                   " case at this generation, so the role relies on word "
                   "order");
    }
    pieces.push_back({word, gloss});
  };

  auto realizeVerb = [&]() {
    const std::string stem = t.text(clause.predicate);
    if (stem.empty()) {
      r.warnings.push_back(
          ja ? "述語 " + conceptGloss(clause.predicate) +
                   " はこの世代の語彙にありません"
             : "predicate \"" + conceptGloss(clause.predicate) +
                   "\" has no form in this language at this generation");
      return;
    }
    if (!lexicalTrace.empty()) lexicalTrace += ", ";
    lexicalTrace += conceptGloss(clause.predicate) + " -> " + stem;

    std::string word = stem;
    std::string gloss = conceptGloss(clause.predicate);

    if (clause.tense == STense::Past) {
      std::string pm = markerText(t, lang::concepts::kPastMarker);
      if (pm.empty()) {
        r.warnings.push_back(ja ? "過去標識が失われているため時制は表現されません"
                                : "the past marker has been lost, so tense is "
                                  "not expressed");
      } else {
        word += pm;
        gloss += "-PST";
        if (!morphTrace.empty()) morphTrace += "; ";
        morphTrace += stem + " + " + pm + " (PST)";
      }
    }
    if (clause.negated) {
      std::string nm = markerText(t, lang::concepts::kNegationMarker);
      if (nm.empty()) {
        r.warnings.push_back(ja ? "否定標識が失われているため否定は表現されません"
                                : "the negation marker has been lost, so "
                                  "negation is not expressed");
      } else {
        word += nm;
        gloss += "-NEG";
        if (!morphTrace.empty()) morphTrace += "; ";
        morphTrace += stem + " + " + nm + " (NEG)";
      }
    }

    // The future exists only once the motion-verb chain has produced a
    // grammatical future tense (PRD 14 + translation PRD 44).
    std::string aux;
    if (clause.tense == STense::Future) {
      if (g.tenseSystem == TenseSystem::PresentPastFuture) {
        if (const GrammaticalizationChain* ch =
                t.chain(GrammaticalizationTarget::FutureMarker))
          aux = t.text(ch->source);
      }
      if (aux.empty()) {
        r.warnings.push_back(
            ja ? "この世代には文法的な未来形がないため、未来は表現されません"
               : "this generation has no grammatical future tense, so the "
                 "future is not marked");
      }
    }

    const bool verbFinal =
        g.wordOrder == WordOrder::SOV || g.wordOrder == WordOrder::OSV;
    if (!aux.empty() && !verbFinal) pieces.push_back({aux, "FUT"});
    pieces.push_back({word, gloss});
    if (!aux.empty() && verbFinal) pieces.push_back({aux, "FUT"});
  };

  for (const Slot& slot : slotOrder(g.wordOrder)) {
    if (slot.verb) {
      realizeVerb();
      continue;
    }
    for (const SemanticNP& np : clause.arguments)
      if (np.role == slot.role) realizeNoun(np);
  }

  if (clause.type == SentenceType::Question) {
    std::string q = markerText(t, lang::concepts::kQuestionMarker);
    if (!q.empty()) {
      pieces.push_back({q, "Q"});
    } else {
      r.warnings.push_back(
          ja ? "この言語には疑問の標識がないため、疑問は語順や抑揚に依存します"
             : "this language has no question particle, so the question "
               "relies on word order or intonation");
    }
  }
  if (clause.type == SentenceType::Imperative) {
    r.warnings.push_back(ja ? "命令形はこの意味グラフでは区別されません"
                            : "the imperative is not distinguished in the "
                              "semantic graph");
  }

  if (pieces.empty()) {
    r.error = ja ? "この世代の語彙では文を生成できませんでした"
                 : "nothing could be realized in this language at this "
                   "generation";
    return r;
  }

  for (std::size_t i = 0; i < pieces.size(); ++i) {
    if (i) r.outputText += " ";
    r.outputText += pieces[i].surface;
  }
  r.outputIPA = "/" + r.outputText + "/";

  // Two-line interlinear gloss (PRD 52).
  std::string line1, line2;
  for (std::size_t i = 0; i < pieces.size(); ++i) {
    if (i) {
      line1 += "  ";
      line2 += "  ";
    }
    int w = std::max(displayWidth(pieces[i].surface),
                     displayWidth(pieces[i].gloss));
    line1 += pieces[i].surface;
    line1.append(static_cast<std::size_t>(w - displayWidth(pieces[i].surface)),
                 ' ');
    line2 += pieces[i].gloss;
    line2.append(static_cast<std::size_t>(w - displayWidth(pieces[i].gloss)),
                 ' ');
  }
  r.interlinear = line1 + "\n" + line2;

  if (!lexicalTrace.empty()) addStep(r, "lexicon", lexicalTrace);
  if (!morphTrace.empty()) addStep(r, "morphology", morphTrace);
  addStep(r, "syntax",
          ja ? std::string("語順 ") + wordOrderName(g.wordOrder) +
                   " に従って配置しました"
             : std::string("arranged according to ") +
                   wordOrderName(g.wordOrder) + " word order");
  addStep(r, "output", r.outputText);

  r.ok = true;
  score(r);
  return r;
}

// -------------------------------------------------------------- translate ---

TranslationResult TranslationEngine::translate(LanguageStateId source,
                                               LanguageStateId target,
                                               const std::string& input) const {
  TranslationResult analysis = analyze(source, input);
  if (!analysis.ok) return analysis;

  TranslationResult out = realize(analysis.semantics, target);
  out.semantics = analysis.semantics;
  if (out.meaningText.empty()) out.meaningText = analysis.meaningText;

  out.steps.insert(out.steps.begin(), analysis.steps.begin(),
                   analysis.steps.end());
  out.warnings.insert(out.warnings.begin(), analysis.warnings.begin(),
                      analysis.warnings.end());
  score(out);
  return out;
}

}  // namespace lang
