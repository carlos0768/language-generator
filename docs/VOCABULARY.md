# Vocabulary

Each bundled source language ships with **5,044 concepts**: the 40 hand-written
PRD core words, 4 grammatical markers, and 5,000 generated conversational
words. Concept ids are shared across every language, which is what lets
translation go through meaning instead of through words.

| ids | what | where |
| --- | --- | --- |
| 1–40 | the PRD's core demo vocabulary (father, water, hundred, …) | `ProtoX.cpp`, `SampleLanguages.cpp` |
| 90–99 | grammatical markers (past, plural, negation, question, articles) | same |
| 100–5099 | conversational vocabulary | `CoreVocabulary.cpp` (generated) |

Composition of the generated part: ~3,900 nouns, ~450 adjectives, ~370 verbs,
~220 adverbs, plus pronouns and numerals.

## Where the words come from

Nothing is hand-transcribed, so both sides of a concept carry a real
pronunciation:

- **Japanese** surface forms, readings and parts of speech come from
  **JMdict**; the reading is converted to the engine's IPA by `kanaToIpa`
  (`Translation.cpp`), which handles gemination (ラッパ → `ɾappa`),
  palatalization (キャベツ → `kjabetsɯ`), loanword syllables (ファイル →
  `ɸaiɾɯ`) and the orthographic long vowels (がっこう → `gakkoː`, おおきい →
  `oːkiː`). The converter reproduces the hand-written core entries exactly.
- **English** pronunciations come from **CMUdict**, mechanically converted
  from ARPAbet to IPA (`father` → `fɑðəɹ`).
- **Ordering** comes from **wordfreq**: `frequency` descends with real-world
  frequency, so the words that change first under lexical diffusion are the
  ones that change first in real languages.
- **Proto-X**, being fictional, gets a procedurally generated root per concept
  id, built from its own phonotactics (`protoRoot` in `ProtoX.cpp`). Same id →
  same root, always.

Single-character Japanese entries are **not** taken from JMdict: its first
sense for a lone kanji is often a rare or archaic reading (一 → "beginning",
前 → さき). Those 267 words are written by hand in
`tools/generate_vocabulary.py` and then verified — every reading must exist in
JMdict for that surface, every gloss must exist in CMUdict.

See [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md): the generated word
list is a derivative of JMdict and carries CC BY-SA 4.0.

## Regenerating

```sh
pip install jamdict-data wordfreq
python3 -c "import jamdict_data,lzma,pathlib;
p=pathlib.Path(jamdict_data.__file__).parent/'jamdict.db.xz';
open('jamdict.db','wb').write(lzma.open(p).read())"
curl -LO https://raw.githubusercontent.com/cmusphinx/cmudict/master/cmudict.dict
python3 tools/generate_vocabulary.py --out engine/src/CoreVocabulary.cpp
```

Ids are assigned by frequency rank, so regenerating with different data
renumbers concepts — saved projects are keyed by id and would need to be
re-simulated.

## Japanese inflection

`CoreVocabulary.h` records an inflection class per entry (ichidan, the nine
godan rows, kuru, suru, i-adjective, na-adjective), and
`JapaneseMorphology.cpp` expands it into the forms the analyzer accepts:

```
食べる  食べます  食べた  食べました  食べない  食べません  食べなかった  食べませんでした
書く    書きます  書いた  書きました  書かない  書きません  ...
大きい            大きかった          大きくない            大きく
```

The same conjugator serves the hand-written core concepts (their classes are
listed at the top of `japaneseInflection`), so 行きました and 飲みませんでした
resolve exactly like 走りました does.

## Coverage, and what happens outside it

5,000 concepts covers ordinary conversation, not the whole language. Input the
vocabulary does not have is handled explicitly, never silently:

- an unknown **noun** is **borrowed** — read as IPA (kana is transliterated)
  and run through the language's recorded sound changes, with a warning
- an unknown **verb** cannot be borrowed, so the translation fails and names
  the word
- **adjectives** attach to their noun as modifiers in the semantic graph;
  **adverbs** have no slot and are reported as lost

See [TRANSLATION.md](TRANSLATION.md).
