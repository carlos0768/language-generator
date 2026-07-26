#pragma once

#include <optional>
#include <string>

#include "lang/Features.h"
#include "lang/Types.h"

namespace lang {

// IPA display helpers. Symbols are derived from features on demand; they are
// presentation only and never used for engine logic.

// IPA symbol for a feature bundle (best effort; falls back to a bracketed
// feature description for combinations with no conventional symbol).
std::string ipaSymbol(const Features& f);
std::string ipaSymbol(PhonemeId id);

// Reverse lookup for building languages from IPA text (e.g. "pater").
// Recognizes single-codepoint symbols plus common digraphs (tʃ, dʒ, ts, dz).
std::optional<Features> featuresForSymbol(const std::string& symbol);

// Render a phonemic form, e.g. {p,a,t,e,r} -> "pater".
std::string formToString(const PhonemicForm& form);

// Parse an IPA string into a form. Returns std::nullopt on any unknown
// symbol. Understands the same inventory as featuresForSymbol.
std::optional<PhonemicForm> parseForm(const std::string& text);

// Human-readable natural-class description, e.g. "voiceless velar stop" /
// "無声軟口蓋閉鎖音". Used for auto-generated rule descriptions.
std::string describeMatcher(const FeatureMatcher& m,
                            DescLang lang = DescLang::English);
std::string describeFeatures(const Features& f,
                             DescLang lang = DescLang::English);

}  // namespace lang
