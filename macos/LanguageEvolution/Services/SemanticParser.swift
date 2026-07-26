import Foundation
import LangBridge

/// The semantic graph, mirroring `lang::SemanticClause`.
///
/// This is the *only* thing the AI is allowed to produce. The C++ engine
/// remains the sole authority on what the target language actually says: it
/// takes this graph and generates the surface form from the grammar and
/// vocabulary of the requested generation.
struct SemanticClause: Codable, Equatable {
    struct Argument: Codable, Equatable {
        var role: String        // agent | patient | recipient | location
        var concept: UInt32
        var number: String      // singular | plural
        var definiteness: String  // unspecified | definite | indefinite
    }

    var predicate: UInt32
    var arguments: [Argument]
    var tense: String    // present | past | future
    var negated: Bool
    var type: String     // declarative | question | imperative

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

        Rules:
        - Choose `predicate` and every `concept` from the numbered inventory \
          below. Never invent an id.
        - If the sentence's meaning has no matching concept, choose the closest \
          available one; the simulator's vocabulary is deliberately small.
        - `role` describes the semantic relation, not the surface position: the \
          agent is the doer even in a passive sentence.
        - `tense` is the time of the event; `type` is the speech act.
        - Ignore modifiers (adjectives, adverbs, quantities): the representation \
          has no slot for them.

        Concept inventory:
        \(conceptList)
        """
    }

    private var schema: [String: Any] {
        [
            "type": "object",
            "additionalProperties": false,
            "required": ["predicate", "arguments", "tense", "negated", "type"],
            "properties": [
                "predicate": [
                    "type": "integer",
                    "enum": verbIds,
                    "description": "Concept id of the event or state.",
                ],
                // NOTE: the structured-output validator supports only a
                // subset of JSON Schema — array/number constraints like
                // maxItems/minimum/maximum are rejected with HTTP 400, so
                // limits live in the prompt and are clamped client-side.
                "arguments": [
                    "type": "array",
                    "description": "The clause's arguments, at most one per role.",
                    "items": [
                        "type": "object",
                        "additionalProperties": false,
                        "required": ["role", "concept", "number", "definiteness"],
                        "properties": [
                            "role": [
                                "type": "string",
                                "enum": ["agent", "patient", "recipient", "location"],
                            ],
                            "concept": ["type": "integer", "enum": conceptIds],
                            "number": [
                                "type": "string",
                                "enum": ["singular", "plural"],
                            ],
                            "definiteness": [
                                "type": "string",
                                "enum": ["unspecified", "definite", "indefinite"],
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
