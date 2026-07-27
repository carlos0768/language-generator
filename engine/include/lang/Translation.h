#pragma once

#include <string>
#include <vector>

#include "lang/SimulationResult.h"
#include "lang/Types.h"

namespace lang {

// Translation subsystem (addendum PRD). Architecture: source surface text ->
// analysis -> language-neutral semantic clause -> target realization ->
// target surface text. Never word-by-word replacement (PRD 81): meaning is
// separated from form, and every stage is traceable (PRD 3.3/47).

// A language state = language + point in time (PRD 43).
struct LanguageStateId {
  LanguageId language = 0;
  Generation generation = 0;
};

enum class SemanticRole : std::uint8_t {
  Agent,
  Patient,
  Recipient,
  Location,
};

enum class STense : std::uint8_t { Present, Past, Future };
enum class SNumber : std::uint8_t { Singular, Plural };
enum class SDefiniteness : std::uint8_t { Unspecified, Definite, Indefinite };
enum class SentenceType : std::uint8_t { Declarative, Question, Imperative };

const char* roleName(SemanticRole r);

struct SemanticNP {
  SemanticRole role = SemanticRole::Agent;
  MeaningId conceptId = 0;
  SNumber number = SNumber::Singular;
  SDefiniteness definiteness = SDefiniteness::Unspecified;

  // Adjectives attached to this phrase ("cold water"), as concept ids. The
  // graph keeps them on the noun, so each language places them by its own
  // rules rather than by the source language's word order.
  std::vector<MeaningId> modifiers;

  // A word outside the concept inventory (conceptId == 0): it is borrowed
  // into the source language and run through the recorded sound-change
  // history, so even "banana" reaches the target generation in a historically
  // correct shape instead of being silently replaced by a nearby concept.
  PhonemicForm loanForm;
  std::string loanGloss;

  bool operator==(const SemanticNP&) const = default;
};

// The MVP semantic representation (PRD 6/7): a single-clause graph with a
// predicate node, role-labeled argument nodes, and clause-level features.
struct SemanticClause {
  MeaningId predicate = 0;
  std::vector<SemanticNP> arguments;
  STense tense = STense::Present;
  bool negated = false;
  SentenceType type = SentenceType::Declarative;

  bool operator==(const SemanticClause&) const = default;
};

// Serializable form of the semantic graph (PRD 71). The JSON form is also the
// contract with the optional AI analyzer: an external model may only produce
// this structure, never target-language text (PRD 70).
std::string clauseToJson(const SemanticClause& clause);
bool clauseFromJson(const std::string& text, SemanticClause& out,
                    std::string& error);

struct TranslationStep {
  std::string stage;   // "analysis", "semantics", "lexical", ...
  std::string detail;
};

// PRD 46: output plus enough intermediate information for UI inspection.
struct TranslationResult {
  bool ok = false;
  std::string error;

  std::string outputText;   // surface phonemic rendering
  std::string outputIPA;    // same, wrapped /.../ (PRD 53)
  std::string interlinear;  // two-line interlinear gloss (PRD 52)
  std::string meaningText;  // the semantic graph read back as a sentence

  SemanticClause semantics;
  std::vector<TranslationStep> steps;
  std::vector<std::string> warnings;  // e.g. information loss (PRD 31)
  double confidence = 0.0;            // PRD 33
};

// Deterministic (PRD 66), fully local (PRD 68) translation over the states
// of one simulation. Understanding generated languages uses the engine's own
// grammar knowledge (PRD 57): the same realization tables run in reverse.
class TranslationEngine {
 public:
  explicit TranslationEngine(const SimulationResult& result)
      : result_(result) {}

  TranslationResult translate(LanguageStateId source, LanguageStateId target,
                              const std::string& input) const;

  // Exposed for tests and the analysis panel.
  TranslationResult analyze(LanguageStateId source,
                            const std::string& input) const;
  TranslationResult realize(const SemanticClause& clause,
                            LanguageStateId target) const;

  // The concept inventory a clause may refer to: {id, gloss, word class}.
  // Also the vocabulary an external analyzer is restricted to (PRD 70).
  struct ConceptInfo {
    MeaningId id = 0;
    std::string gloss;
    WordClass wordClass = WordClass::Noun;
  };
  std::vector<ConceptInfo> conceptInventory(LanguageStateId state) const;

 private:
  const SimulationResult& result_;
};

// The clause rendered as a readable sentence, for the "meaning" panel.
std::string describeClause(const SemanticClause& clause,
                           const std::vector<TranslationEngine::ConceptInfo>& v,
                           DescLang lang = DescLang::English);

// Kana (hiragana/katakana) to engine IPA, for reading loanwords like バナナ
// without any AI. Empty result if the text contains anything but kana.
std::string kanaToIpa(const std::string& text);

}  // namespace lang
