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

### Loanwords: out-of-vocabulary input

A word the language does not have is **never replaced by a nearby concept**.
Instead it is *borrowed*: the word is read as IPA (kana input is
transliterated — バナナ → `banana`), attached to the clause as a loan node,
and then **evolved through the same recorded sound-change history** as the
rest of the vocabulary — a fresh, deterministic simulation of just that word
that leaves the project untouched:

```
私がバナナを食べる → (北日本語, gen 800)
loan: banana -> bãnãna (gen 47) -> bãnə̃nə (gen 51) -> bãnə̃n (gen 132)
output: dʒadʒ bãnə̃n tʃabəɾ
```

Each rule's S-curve diffusion decides *when* it reaches the loan (frequency
0.5 stand-in), rules whose ceiling is below that never apply (irregular
residue), and a rule stops at its branch's split — a loan never shows a
change the lineage's own vocabulary never received. The borrowing is
disclosed in the warnings and in a `loan` trace stage.

Borrowing is deliberately conservative about word class. In a script written
without spaces, an unknown run needs *nominal evidence* — a following case
particle or plural marker — before it is borrowed; otherwise it could be a
verb, and guessing "noun" would silently reshape the clause. A sentence whose
**verb** is unknown fails with the word named (`私がパンをかじる` →
「未知の語: かじる — 動詞は借用できないため…」), because a predicate cannot be
invented. Unusable words lower the confidence score.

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
exactly one job — and per the PRD's hybrid boundary, **never generates
target-language text**: it parses any input sentence into the
`SemanticClause` JSON above, constrained by a JSON schema whose concept ids
are the simulation's actual inventory. Its faithfulness rules are strict:

- an out-of-inventory noun becomes a **loanword** (`concept: 0` + gloss +
  IPA) which the engine borrows and evolves — never a "close enough" concept.
  Stress marks and syllable dots are stripped before parsing, and a
  pronunciation the engine still cannot read keeps its gloss so the omission
  is reported rather than silently dropped;
- anything else it cannot map goes into an `unmapped` list that the UI shows
  as warnings;
- inferred participants and unrepresentable nuance are declared in `notes`.

The C++ engine then realizes the clause exactly as in the local path.

### Speech

The point of speech here is *pronunciation fidelity*: the output is IPA for a
language that does not exist, so the synthesizer must consume the
pronunciation itself, not spelling. Three backends, tried in order:

1. **Azure Speech** (recommended) — SSML `<phoneme alphabet="ipa">` per
   word: the neural voice is literally driven by the engine's IPA, so the
   evolved sounds are reproduced faithfully *and* naturally. Voice locale is
   chosen from the phoneme inventory (taps/ɯ → ja-JP, nasal vowels → fr-FR,
   …).
2. **OpenAI `gpt-4o-mini-tts`** — natural, but text+instructions only (no
   phoneme input exists in that API), so the pronunciation is an
   approximation.
3. **macOS `AVSpeechSynthesizer`** — offline fallback; also IPA-driven (via
   the phonetic-transcription attribute) but with system-voice quality.

Audio is cached per result and exportable (MP3 for the neural backends, CAF
locally). The speak button always works offline; AIなし mode never touches
the network.

Both API keys are entered in the settings sheet and stored only in the login
keychain. If any AI call fails (no key, network, refusal), the app falls
back to the local path and says so.

## Determinism

`TranslationEngine` holds no mutable state; the same simulation + the same
input + the same states produce byte-identical results in any order, on any
thread count. The AI path is outside this guarantee (models are not
deterministic), which is another reason the engine, not the model, owns the
target text: for a given semantic graph, realization *is* deterministic.
