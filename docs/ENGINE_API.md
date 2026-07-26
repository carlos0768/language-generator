# Engine API

The engine is a static library (`lang_engine`) with no UI or platform
dependencies. Everything lives in namespace `lang`.

## Running a simulation

```cpp
#include "lang/EvolutionEngine.h"
#include "lang/ProtoX.h"

lang::Language source = lang::buildProtoX();   // or languageFromJson(...)

lang::SimulationConfig cfg;
cfg.seed = 483294;
cfg.generations = 800;
cfg.soundChangeRate = 1.0;        // intensity multipliers
cfg.grammarChangeRate = 1.0;
cfg.lexicalReplacementRate = 1.0;
cfg.enableBranching = true;
cfg.branchingRate = 0.004;        // per-language per-generation
cfg.maxLanguages = 3;             // max descendant (leaf) languages
cfg.categoryEnabled[...] = ...;   // per-category toggles (PRD 17)
cfg.threads = 0;                  // execution only; NEVER affects results

lang::EvolutionEngine engine;
lang::SimulationResult result = engine.simulate(source, cfg);
```

Determinism contract: the same `(source, config, seed)` produces a
bit-identical `SimulationResult`, regardless of `threads` and host platform.

## Querying results

```cpp
// Language tree: result.nodes[id], nodes[0] is the root.
for (const lang::LanguageNode& n : result.nodes) { ... }

// Word form at any point in time (binary search + parent-chain walk):
lang::PhonemicForm f = result.formAt(langId, meaningId, generation);
std::string display = lang::formToString(f);   // IPA

// Full derivation chain from the proto-language down to a leaf (PRD 22):
for (const lang::DerivationStep& s : result.derivationChain(langId, meaning)) {
  // s.gen, s.result, s.rule (kNoRule for replacement etc.), s.note
  const std::string& why = s.rule != lang::kNoRule
      ? result.rules[s.rule].description : s.note;
}

// Grammar and phoneme inventory at any time:
const lang::Grammar* g = result.grammarAt(langId, generation);
std::vector<lang::PhonemeId> inv = result.inventoryAt(langId, generation);

// Languages alive at a generation (timeline scrubber):
std::vector<lang::LanguageId> alive = result.languagesAt(generation);

// Events, including inherited ancestor events, chronological (PRD 19/28):
for (lang::EventId id : result.eventsFor(langId)) {
  const lang::EvolutionEvent& e = result.events[id];
  // e.type, e.generation, e.description, e.causes (earlier EventIds)
}
```

## Building languages

```cpp
lang::Language l;
l.name = "Proto-X";

// Phonemes from IPA text (or construct Features directly):
lang::LexicalEntry e;
e.meaning = 1;
e.gloss = "father";
e.form = *lang::parseForm("pater");
e.wordClass = lang::WordClass::Noun;
e.frequency = 0.82f;
e.declensionClass = 0;
l.lexicon.add(std::move(e));

// Grammar with erodable case endings:
l.grammar.wordOrder = lang::WordOrder::SOV;
l.grammar.caseSystem.cases = {lang::GCase::Nominative, ...};
lang::Paradigm p;
p.endings[size_t(lang::GCase::Nominative)] = *lang::parseForm("s");
l.grammar.caseSystem.paradigms.push_back(p);

// Grammaticalization chains (activated when the source meaning exists):
l.chains.push_back({demonstrativeMeaningId,
                    lang::GrammaticalizationTarget::DefiniteArticle,
                    lang::GrammaticalizationStage::Lexical, 0});
```

## Persistence (PRD 32)

```cpp
#include "lang/Serialization.h"

std::string json = lang::projectToJson(result);        // full project
auto loaded = lang::projectFromJson(json);             // optional<SimulationResult>

std::string langJson = lang::languageToJson(source);   // just a language
auto lang2 = lang::languageFromJson(langJson);

bool same = lang::resultsIdentical(a, b);              // canonical deep-equal
```

A project file contains: config + seed, source language, every language node
with full histories, all instantiated rules, and the event log — everything
needed to reopen a simulation or re-verify it (`langevolve verify`).
