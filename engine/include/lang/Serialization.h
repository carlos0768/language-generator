#pragma once

#include <optional>
#include <string>

#include "lang/LanguageModel.h"
#include "lang/SimulationConfig.h"
#include "lang/SimulationResult.h"

namespace lang {

// JSON persistence (PRD 32). A project file bundles the source language, the
// evolved tree with full history, rules, events, config and seed, so a saved
// simulation can be reopened and re-verified.

std::string languageToJson(const Language& lang, bool pretty = true);
std::optional<Language> languageFromJson(const std::string& json);

std::string projectToJson(const SimulationResult& result, bool pretty = true);
std::optional<SimulationResult> projectFromJson(const std::string& json);

// Deep equality via canonical serialization; used by determinism checks.
bool resultsIdentical(const SimulationResult& a, const SimulationResult& b);

}  // namespace lang
