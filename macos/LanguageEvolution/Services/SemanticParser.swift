import Foundation
import LangBridge

/// The semantic graph, mirroring `lang::SemanticClause`, plus the analyzer's
/// own honesty fields (`unmapped`, `notes`) which the engine ignores.
///
/// This is the *only* thing the AI is allowed to produce. The C++ engine
/// remains the sole authority on what the target language actually says: it
/// takes this graph and generates the surface form from the grammar and
/// vocabulary of the requested generation.
struct SemanticClause: Codable, Equatable {
    struct Argument: Codable, Equatable {
        var role: String        // agent | patient | recipient | location
        var concept: UInt32     // 0 = loanword (gloss + ipa filled in)
        var number: String      // singular | plural
        var definiteness: String  // unspecified | definite | indefinite
        /// Adjectives describing this phrase, as concept ids ("cold water").
        var modifiers: [UInt32]
        /// Loanword fields (concept == 0): the original word and its IPA.
        /// The engine borrows the word and runs the recorded sound-change
        /// history over it. Empty for normal concepts.
        var gloss: String
        var ipa: String
    }

    var predicate: UInt32
    var arguments: [Argument]
    var tense: String    // present | past | future
    var negated: Bool
    var type: String     // declarative | question | imperative

    /// Input words that could be neither mapped to a concept nor borrowed
    /// (e.g. an unknown verb). Surfaced to the user as warnings — never
    /// silently replaced by a "close enough" concept.
    var unmapped: [String]
    /// One short sentence about interpretation choices (inferred subject,
    /// nuance that cannot be represented), or empty.
    var notes: String

    var json: String {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.sortedKeys]
        guard let data = try? encoder.encode(self),
              let text = String(data: data, encoding: .utf8)
        else { return "{}" }
        return text
    }
}

/// Turns a free-form sentence into a `SemanticClause` using Claude.
///
/// The concept inventory of the source language state is embedded in the
/// request, and the JSON schema restricts `concept`/`predicate` to those ids,
/// so the model cannot invent vocabulary the simulated language does not have.
struct SemanticParser {
    let concepts: [LEConcept]

    private var conceptList: String {
        concepts
            .map { "\($0.conceptId) = \($0.gloss) (\($0.wordClass))" }
            .joined(separator: "\n")
    }

    private var conceptIds: [UInt32] { concepts.map { $0.conceptId } }
    private var verbIds: [UInt32] {
        let verbs = concepts.filter { $0.wordClass == "verb" }.map { $0.conceptId }
        return verbs.isEmpty ? conceptIds : verbs
    }

    private var systemPrompt: String {
        """
        You analyze a sentence into a language-neutral meaning representation \
        for a historical-linguistics simulator. You never translate and never \
        produce words in any target language — a separate engine generates the \
        output from the structure you return.

        Faithfulness rules (the user sees exactly what you decide):
        - Choose `predicate` and every `concept` strictly from the numbered \
          inventory below. NEVER substitute a different meaning for a word \
          that is not in the inventory ("banana" must not become "fish").
        - A NOUN that is not in the inventory becomes a loanword: use \
          `concept` 0 and fill `gloss` with the original word and `ipa` with \
          its pronunciation in IPA (plain segments, e.g. "banana", "koːçiː"; \
          no stress marks or syllable dots). The simulator borrows the word \
          and runs its sound-change history over it. For normal concepts, \
          `gloss` and `ipa` are empty strings.
        - A VERB or anything else outside the inventory cannot be borrowed: \
          put the original word in `unmapped` and leave it out of the graph.
        - Include only participants the sentence itself expresses. If the \
          grammar forces you to infer one (e.g. a dropped Japanese subject), \
          you may add it, but say so in `notes`.
        - `definiteness` is "unspecified" unless the source sentence marks it \
          with an article or demonstrative. Pronouns and proper names are \
          always "unspecified" — they need no article.
        - `role` describes the semantic relation, not the surface position: \
          the agent is the doer even in a passive sentence.
        - `tense` is the time of the event; `type` is the speech act.
        - Nuances the representation cannot hold (desire "〜たい", politeness, \
          aspect, adverbs) go in `notes` as one short Japanese sentence — do \
          not bend the graph to approximate them.
        - Adjectives go in the argument's `modifiers` list as concept ids, \
          not as separate arguments. Use an empty list when there are none.
        - At most one argument per role.

        Concept inventory:
        \(conceptList)
        """
    }

    // NOTE: the structured-output validator supports only a subset of JSON
    // Schema — array/number constraints like maxItems/minimum/maximum are
    // rejected with HTTP 400, so limits live in the prompt instead.
    private var schema: [String: Any] {
        [
            "type": "object",
            "additionalProperties": false,
            "required": ["predicate", "arguments", "tense", "negated", "type",
                         "unmapped", "notes"],
            "properties": [
                "predicate": [
                    "type": "integer",
                    "enum": verbIds,
                    "description": "Concept id of the event or state.",
                ],
                "arguments": [
                    "type": "array",
                    "description": "The clause's arguments, at most one per role.",
                    "items": [
                        "type": "object",
                        "additionalProperties": false,
                        "required": ["role", "concept", "number", "definiteness",
                                     "modifiers", "gloss", "ipa"],
                        "properties": [
                            "role": [
                                "type": "string",
                                "enum": ["agent", "patient", "recipient", "location"],
                            ],
                            "concept": [
                                "type": "integer",
                                "enum": [0] + conceptIds,
                                "description": "A concept id, or 0 for a loanword.",
                            ],
                            "number": [
                                "type": "string",
                                "enum": ["singular", "plural"],
                            ],
                            "definiteness": [
                                "type": "string",
                                "enum": ["unspecified", "definite", "indefinite"],
                            ],
                            "modifiers": [
                                "type": "array",
                                "items": ["type": "integer", "enum": conceptIds],
                                "description": "Adjective concept ids describing this phrase.",
                            ],
                            "gloss": [
                                "type": "string",
                                "description": "Loanword only: the original word. Else empty.",
                            ],
                            "ipa": [
                                "type": "string",
                                "description": "Loanword only: plain IPA segments. Else empty.",
                            ],
                        ],
                    ],
                ],
                "tense": ["type": "string", "enum": ["present", "past", "future"]],
                "negated": ["type": "boolean"],
                "type": [
                    "type": "string",
                    "enum": ["declarative", "question", "imperative"],
                ],
                "unmapped": [
                    "type": "array",
                    "items": ["type": "string"],
                    "description": "Source words with no matching concept, verbatim.",
                ],
                "notes": [
                    "type": "string",
                    "description": "One short Japanese sentence on interpretation choices, or empty.",
                ],
            ],
        ]
    }

    func parse(_ sentence: String, using client: ClaudeClient) async throws -> SemanticClause {
        try await client.structured(
            system: systemPrompt,
            user: "Analyze this sentence:\n\n\(sentence)",
            schema: schema,
            maxTokens: 1024
        )
    }
}
