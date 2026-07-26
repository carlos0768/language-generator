# Architecture

```
SwiftUI (macos/LanguageEvolution)
   │
   ▼
Objective-C++ Bridge (LESimulationBridge)
   │
   ▼
C++20 Language Evolution Engine (engine/, namespace lang)
```

The engine has zero platform or UI code. The same sources are built by CMake
(Linux, CLI, tests, benchmarks) and by Swift Package Manager (macOS app), so
it can be reused in command-line tools, Python bindings, research pipelines,
or servers.

## Engine modules

| Header | Responsibility |
|---|---|
| `lang/Types.h` | compact ids: `PhonemeId` (16-bit), `MeaningId`, `RuleId`, `LanguageId`, `EventId`, `Generation`; `PhonemicForm = vector<PhonemeId>` |
| `lang/Features.h` | phonological feature bundles, `FeatureMatcher` (natural classes), `FeatureDelta` (transformations), packed id encode/decode |
| `lang/Phonemes.h` | IPA rendering/parsing (presentation only) |
| `lang/Lexicon.h` | lexical entries: meaning, gloss, form, word class, frequency, morphology |
| `lang/Grammar.h` | word order, case system with phonemic paradigm endings, tense, articles, gender, agreement |
| `lang/Grammaticalization.h` | the directional cline Lexical → ... → Fossilized |
| `lang/Rule.h` | sound-change rules: target, environment, transformation, S-curve diffusion, active range |
| `lang/RuleApply.h` | matching + simultaneous batch application |
| `lang/RuleLibrary.h` | 12 parameterized category generators |
| `lang/GrammarCoupling.h` | ending-homophony analysis, case merger |
| `lang/Rng.h` | portable deterministic RNG |
| `lang/LanguageModel.h` | `Language`, `LanguageNode` (delta storage), derivation timelines, snapshots |
| `lang/EvolutionEngine.h` | `simulate(source, config)` |
| `lang/SimulationResult.h` | result + all timeline queries |
| `lang/Serialization.h` | JSON project persistence |
| `lang/ProtoX.h` | bundled demo language |

## Phonemes as packed feature ids

A `PhonemeId` **is** its feature bundle, bit-packed into 16 bits
(consonants: place/manner/voiced/aspirated/prenasalized; vowels:
height/backness/rounded/long/nasalized). Consequences:

- id ↔ features conversion is a pure function — no lookup table;
- there is **no shared mutable phoneme registry**, so concurrently simulated
  branches share nothing — a precondition for deterministic parallelism;
- a transformation that produces a brand-new sound simply produces a new id;
  inventory changes are detected by diffing active-id sets.

IPA symbols are derived from features on demand and used only for display.

## Sound change

A rule is `target` (a `FeatureMatcher`, e.g. voiceless velar stops) +
`environment` (slot sequences before/after: `V_V`, `_#`, `#_`, `_[front V]`,
`C_C`) + optional position requirement (non-initial vowel approximates
"unstressed" under an initial-stress assumption) + a `Transformation`
(set-features / delete / insert / metathesize / copy-from-neighbor).

Application is **simultaneous**: all sites are found against the input form,
then applied as one batch (Neogrammarian regularity — a rule cannot feed
itself within a single application). Deletion respects a minimal-word
constraint (free words never drop below two segments); bound suffixes may
erode to zero — that is exactly what drives case merger.

Rules are **instantiated from category templates** by `RuleLibrary`: the
engine samples a category (weighted by cross-linguistic frequency), then
samples concrete parameters against the phonemes actually present.

## Lexical diffusion

Each rule carries an S-curve `Diffusion {initialAdoption, spreadRate,
maxAdoption}`. At rule birth, eligible words are ranked by frequency
(frequent words adopt reductive changes first) and each gets an adoption
threshold; a word adopts in the first generation where the logistic adoption
level reaches its threshold. Applicability is re-checked at adoption time, so
changes can be bled by earlier ones. `maxAdoption < 1` leaves irregular
residue words. Paradigm endings behave as maximally frequent items: they
adopt as soon as a rule starts spreading.

## Grammar–phonology coupling

Per generation and branch:

1. case-paradigm endings are eroded by the same active rules (in suffix
   mode: the left edge is a stem boundary, the right edge is word-final);
2. endings are bucketed per declension: case pairs identical in **every**
   declension merge deterministically, pairs identical in at least half
   merge probabilistically (`CaseLoss` events, with the causing sound-change
   events recorded in `causes`);
3. when at most two distinct cases remain, per-generation pressure builds
   toward a fixed SVO order (`WordOrderShift`, whose `causes` cite the case
   mergers) — the PRD's "case erosion → ambiguity → fixed order" chain;
4. grammaticalization chains advance along the cline (never backward); at
   the function-word stage they update the grammar (articles, future tense)
   and advanced stages phonologically reduce the source word.

## Determinism

Requirement: same (source, config, seed) → identical results — including
across platforms and thread counts.

- `std::uniform_*_distribution` is **not** bit-identical between libstdc++
  and libc++, so `lang::Rng` is a hand-rolled splitmix64 with hand-rolled
  unit-interval and Lemire bounded conversions.
- The branching topology (which language splits at which generation) is
  planned up front from a dedicated RNG stream — a pure function of
  (seed, config).
- Each branch's RNG is seeded purely from its identity:
  `mix(seed, languageId, birthGen)`. A branch's stream is therefore
  independent of sibling branches and of thread scheduling.
- All iteration orders are fixed (words by meaning, rules by creation,
  cases by enum order).
- Branch results are merged in language-id order, remapping branch-local
  rule/event indices by deterministic offsets.

Tests enforce: same-seed identity, serial-vs-parallel identity, branch
independence (the root's pre-split event stream is identical with branching
on or off), and a pinned RNG stream value.

## Delta-based language storage

`LanguageNode` stores only its **own** history: word timelines (sparse — one
entry per actual change, with the full form so "form at generation G" is a
binary search, not a replay), grammar snapshots (written only when grammar
changes), inventory deltas (with cumulative sets), and event ids. Queries
for generations before the node's birth walk up the parent chain — the
version-control model of PRD 30. The root seeds initial states at
generation 0 so every query chain terminates.

During simulation each live branch holds one materialized `Language`
(copy-on-write at the split point); descendants of a split are simulated in
parallel (`std::async` per subtree), which is safe because branches share
nothing and their RNGs are identity-seeded.

## Performance

PRD target: 10,000 words × 1,000 generations × 10 languages, interactive.
Measured in this repository's Linux dev container (4 cores):

```
demo-size (33w x 800g x 3L)       ~5 ms
PRD target, serial             ~1.24 s
PRD target, parallel           ~0.43 s
```

Key techniques: phoneme ids instead of strings; per-rule eligible-word lists
computed once at rule birth; incremental phoneme-usage counts instead of
per-generation inventory scans; Poisson-count sampling for lexical
replacement instead of a Bernoulli draw per word; sparse event-sourced
histories.
