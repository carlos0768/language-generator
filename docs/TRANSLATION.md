# Translation

The translator renders a sentence in any language of the family tree **at any
generation** — including languages that only exist because the simulation
invented them. It follows the addendum PRD: translation goes through meaning,
never word-by-word, and every step is explainable.

## Pipeline

```
source text ──▶ analysis ──▶ SemanticClause ──▶ realization ──▶ target text
                (source        (language-         (target
                 state)         neutral)           state)
```

A *language state* is a `(language, generation)` pair. Both ends of a
translation are states, so all directions work with one mechanism:

- modern Japanese → its own descendant 800 generations later
- an evolved form → back into the modern source language
- one descendant → its sister language (via the shared meaning)

### The semantic graph

`SemanticClause` (engine/include/lang/Translation.h) is the interlingua:

```json
{
  "predicate": 24,
  "tense": "past",
  "negated": false,
  "type": "declarative",
  "arguments": [
    {"role": "agent",   "concept": 1, "number": "singular", "definiteness": "definite"},
    {"role": "patient", "concept": 2, "number": "singular", "definiteness": "unspecified"}
  ]
}
```

Concepts are `MeaningId`s — the same stable ids the evolution engine tracks
through sound change and lexical replacement. Arguments are canonically
ordered by role, so two analyses of the same meaning compare equal no matter
how the input was scrambled.

### Analysis (text → graph)

Two deterministic strategies run and the one that recognizes more content
words wins:

- **Gloss mode** — the input is written the way a human writes the source
  language: `父が水を飲んだ`, `the father drank the water`. Japanese case
  particles assign roles directly; English uses a function-word table,
  an irregular-verb table and `-s`/`-ed` morphology.
- **Form mode** — the input is the *language itself* at some generation
  (e.g. copied from the vocabulary view). Every meaning's surface form at the
  source generation is computed via `formAt`, then case/plural/past/negation
  suffixes are peeled using the same tables the realizer attaches. This is
  the PRD's "the engine understands its own languages": the realizer run in
  reverse.

Unmatched words become warnings, not failures, and lower the confidence
score.

### Realization (graph → text)

Everything is looked up **at the target generation** — this is the historical
consistency requirement:

| clause feature | realized with |
| --- | --- |
| argument roles | case endings from the paradigm *as eroded by that generation*; if the case is gone, word order carries the role (and a warning says so) |
| word order | `grammarAt(target)` — SOV before the shift, SVO after |
| past / plural / negation | the *current form* of the marker lexemes (concepts 90–92), which erode under the same sound changes as every other word |
| question | the question-particle lexeme (93) if the language has one |
| definiteness | only if `articleSystem` allows it at that generation — either an article the language was born with (96/97) or the current form of the demonstrative/"one" that grammaticalized into one |
| future | only once the go-chain has produced a grammatical future tense |

Information the target state cannot express is *dropped with a warning* — a
language without articles simply does not say "the", and the UI explains
that.

### Explainability

Every result carries: the output in IPA, a two-line interlinear gloss, the
readable meaning, a stage-by-stage trace (analysis → semantics → lexicon →
morphology → syntax → output), warnings, and a confidence score derived from
the warnings.

## CLI

```sh
langevolve simulate --builtin japanese --out project.json --generations 800
langevolve translate project.json --from 0:0 --to 1:800 --text "父が水を飲んだ" --trace
langevolve translate project.json --from 1:800 --to 0:0 --text "dʒadʒ me nø̃mta"
```

`--from` / `--to` take `LANG:GEN`. `--trace` prints the pipeline; `--json`
prints the semantic graph.

## The AI layer (optional, Claude)

The app has an **AIなし / Claudeで意味解析** switch. Default is AIなし:
everything above is local, deterministic and offline.

With AI on, Claude (`claude-opus-5`, raw HTTPS to `POST /v1/messages`) does
exactly two jobs — and per the PRD's hybrid boundary, **never generates
target-language text**:

1. **Semantic analysis of arbitrary sentences.** The local analyzer only
   knows the bundled vocabulary and morphology tables. Claude parses any
   input sentence into the `SemanticClause` JSON above, constrained by a JSON
   schema whose concept ids are the simulation's actual inventory — it cannot
   invent vocabulary. The C++ engine then realizes the clause exactly as in
   the local path.
2. **Pronunciation planning for speech.** Anthropic's API has no
   text-to-speech endpoint, so audio is a two-step split: Claude chooses the
   voice locale that best fits the evolved phoneme inventory, substitutes
   segments no synthesizer can articulate, and sets rate/pitch; macOS
   `AVSpeechSynthesizer` renders the waveform from IPA (via the phonetic
   transcription attribute). With AI off, a deterministic IPA-normalization
   table makes the same decisions, so the speak button always works.

The API key is entered in the settings sheet and stored only in the login
keychain. If the AI path fails for any reason (no key, network, refusal),
the app falls back to the local analyzer and says so.

## Determinism

`TranslationEngine` holds no mutable state; the same simulation + the same
input + the same states produce byte-identical results in any order, on any
thread count. The AI path is outside this guarantee (models are not
deterministic), which is another reason the engine, not the model, owns the
target text: for a given semantic graph, realization *is* deterministic.
