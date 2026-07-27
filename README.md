# Language Evolution Simulator

A native macOS application (SwiftUI) with a UI-independent C++20 engine that
simulates how a language may evolve over hundreds or thousands of years —
sound change, lexical diffusion, grammatical change, grammaticalization, and
branching into descendant languages.

Instead of generating arbitrary fictional languages, the simulator applies
historically plausible, feature-based linguistic changes:

```
=== hundred ===
  gen 0     kenti
    | Vowel reduction: unstressed vowels become schwa (i -> ə)
  gen 32    kentə
    | Palatalization: velar stops become postalveolar affricates before front vowels (k -> tʃ)
  gen 60    tʃentə
    | Final unstressed vowels are deleted (e -> 0)
  gen 213   tʃent
    | Vowel raising: close-mid front vowels are raised (e -> i)
  gen 352   tʃin
    | Nasalization: vowels nasalize before nasals (i -> ĩ)
  gen 552   tʃĩn
```

While the words evolve, the grammar evolves with them — and the two are
coupled: case endings erode under the same sound changes as words; when
endings become homophonous the cases merge; when few cases remain, pressure
grows toward fixed SVO word order. Every change is an explainable event with
causal links.

## Highlights

- **Feature-based phonology** — phonemes are bundles of phonological features
  (place, manner, voicing, height, backness, ...), packed into compact 16-bit
  ids. Sound changes operate on natural classes ("voiceless velar stops
  before front vowels"), not string rewrites.
- **12 sound-change categories** — lenition, fortition, palatalization,
  assimilation, final deletion, vowel raising/lowering/fronting/reduction,
  epenthesis, metathesis, nasalization — instantiated as parameterized rules
  sampled against the language's actual inventory.
- **Lexical diffusion** — changes spread word-by-word along an S-curve,
  frequent words first; a ceiling below 100% leaves irregular residue.
- **Grammar model** — word order, case system with real phonemic paradigm
  endings, tense, articles, gender, agreement; grammaticalization clines
  (demonstrative → definite article, "one" → indefinite article, motion verb
  → future marker).
- **Language branching** — delta-based language nodes (parent + own changes,
  like version control); independent branches are simulated in parallel.
- **Deterministic** — same source + config + seed → bit-identical results, on
  any thread count, portable across Linux (libstdc++) and macOS (libc++)
  thanks to a hand-rolled RNG with portable distributions.
- **Fully explainable** — every word keeps its complete derivation chain;
  every event records its causes; the grammar view explains *why* ("case
  endings merged → pressure toward fixed word order").
- **Translation through meaning** — sentences are analyzed into a semantic
  graph and re-generated in any language of the tree *at any generation*,
  with the grammar and vocabulary of that moment; see
  [docs/TRANSLATION.md](docs/TRANSLATION.md). Words the language lacks are
  borrowed and evolved through the recorded sound laws (バナナ → bãnə̃n), not
  substituted. An optional Claude-powered layer parses arbitrary sentences,
  and neural TTS speaks the results from their IPA (Azure phoneme-driven,
  OpenAI fallback); with AI off everything runs locally.

## Repository layout

```
engine/       C++20 simulation engine (CMake; no platform/UI code)
tools/        vocabulary generator (JMdict + CMUdict + wordfreq)
cli/          langevolve command-line tool
tests/        doctest unit tests + CTest end-to-end gates
benchmarks/   performance benchmark (PRD target: 10k words x 1k steps x 10 langs)
data/         bundled Proto-X sample language (JSON)
macos/        SwiftUI app + Objective-C++ bridge
Package.swift Swift Package manifest (open in Xcode)
docs/         architecture, engine API, macOS build guide
```

## Build & test (Linux/CI)

Requires CMake ≥ 3.20 and a C++20 compiler.

```sh
cmake -B build -G Ninja
ninja -C build
ctest --test-dir build            # unit tests + CLI end-to-end gates
./build/cli/langevolve demo       # simulate Proto-X and print histories
./build/benchmarks/lang_bench     # performance check
```

### Bundled source languages

Each source language carries **5,044 concepts** — the PRD's 40 core words,
4 grammatical markers, and 5,000 generated conversational words with real
pronunciations on both sides (JMdict readings converted to IPA for Japanese,
CMUdict for English, procedural roots for Proto-X). See
[docs/VOCABULARY.md](docs/VOCABULARY.md).

Three source languages ship with the simulator, selectable in the app's
config sheet or via `--builtin` on the CLI:

- `proto-x` — the PRD's Indo-European-flavored demo (SOV, 6 fusional cases,
  3 genders, no articles)
- `japanese` — modern Japanese (SOV; the case particles ga/o/no/ni/de/kara
  modeled as agglutinative endings that erode; no articles, no gender)
- `english` — modern English (SVO; articles; residual zero-nominative vs.
  genitive *-s* case; the "going to" chain can innovate a future marker)

Descriptions can be generated in English or Japanese
(`--desc-lang en|ja`; the app defaults to Japanese).

### CLI

```sh
langevolve demo [--builtin proto-x|japanese|english] [--desc-lang en|ja]
           [--seed S] [--generations N]
langevolve simulate [--source data/proto_x.json] --out project.json \
    [--seed S] [--generations N] [--branching 0|1] [--max-languages N]
langevolve inspect project.json --word father          # derivation chain
langevolve inspect project.json --grammar              # grammar timeline
langevolve inspect project.json --phonemes --gen 400   # inventory + diff
langevolve inspect project.json --tree                 # family tree
langevolve inspect project.json --timeline             # event log
langevolve inspect project.json --vocabulary --from 0 --to 800
langevolve translate project.json --from 0:0 --to 1:800 \
    --text "父が水を飲んだ" --trace                     # translate across time
langevolve verify project.json --determinism           # reproducibility gate
langevolve export-source --out proto_x.json            # write the demo language
```

## Build the macOS app

See [docs/BUILD_MACOS.md](docs/BUILD_MACOS.md). Short version:

```sh
# 1. Validate the engine under the Apple toolchain (no Xcode UI needed):
swift run langevolve-spm demo

# 2. Open the package in Xcode and run the LanguageEvolutionApp scheme:
open Package.swift
```

> **Note** — this repository was developed and verified in a Linux
> environment: the C++ engine, CLI, tests, and benchmarks are fully built and
> tested there. The Swift/SwiftUI/Objective-C++ layer is authored but can
> only be compiled on a Mac; if you hit a build issue in the app layer,
> please open an issue with the Xcode error output.

## Design documentation

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — module map, determinism
  strategy, delta-based language storage, grammar–phonology coupling
- [docs/ENGINE_API.md](docs/ENGINE_API.md) — embedding the engine
  (`EvolutionEngine::simulate`, queries, serialization)
- [docs/VOCABULARY.md](docs/VOCABULARY.md) — where the 5,044 concepts come
  from, Japanese inflection, and what happens outside the vocabulary
- [docs/BUILD_MACOS.md](docs/BUILD_MACOS.md) — building the app on a Mac
