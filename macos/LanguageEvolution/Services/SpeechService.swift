import AVFoundation
import Foundation

/// How one utterance should be pronounced.
///
/// Anthropic's API has no speech endpoint — Claude cannot return audio. What
/// it *can* do is decide how an invented language should sound, which is the
/// part a fixed rule table does badly: which real-world voice comes closest to
/// the evolved inventory, which IPA symbols to substitute for segments no
/// synthesizer can articulate, where the stresses and pauses fall. The
/// waveform itself is then rendered locally by `AVSpeechSynthesizer`.
struct PronunciationPlan: Codable, Equatable {
    /// BCP-47 tag of the voice whose phonetics fit best, e.g. "ja-JP".
    var voiceLanguage: String
    /// Per-word IPA, normalized to symbols a synthesizer can pronounce.
    var words: [String]
    /// 0.0–1.0, mapped onto AVSpeechUtterance's rate range.
    var rate: Double
    /// 0.5–2.0.
    var pitch: Double
    /// Why this voice and these substitutions — shown in the UI.
    var notes: String

    /// The offline plan: no network, no key, still speaks.
    static func local(ipa: String) -> PronunciationPlan {
        let words = ipa
            .split(separator: " ")
            .map { IPANormalizer.normalize(String($0)) }
        return PronunciationPlan(
            voiceLanguage: IPANormalizer.bestVoiceLanguage(for: ipa),
            words: words,
            rate: 0.42,
            pitch: 1.0,
            notes: "ローカル規則（AIなし）で音を割り当てました。"
        )
    }
}

/// Deterministic IPA handling used when the AI layer is off.
enum IPANormalizer {
    /// Engine symbols that system voices cannot articulate, mapped to the
    /// nearest thing they can.
    private static let substitutions: [Character: String] = [
        "ɾ": "r", "ɹ": "r", "ʀ": "r", "ʁ": "r",
        "ɯ": "u", "ʉ": "u", "ʊ": "u",
        "ɨ": "i", "ɪ": "i",
        "ç": "h", "ɸ": "f", "β": "v", "ʝ": "j",
        "ɕ": "ʃ", "ʑ": "ʒ", "ʈ": "t", "ɖ": "d",
        "ɡ": "g", "ʔ": "", "ʕ": "", "ħ": "h",
        "ɵ": "ø", "ɘ": "ə", "ɜ": "ə", "ɐ": "a", "ɑ": "a", "ɒ": "ɔ",
        "ɤ": "o", "ʌ": "ə",
    ]

    /// Combining marks (nasalization, dental, ...) and length: dropped, since
    /// they are not part of any system voice's phoneme set.
    private static let dropped: Set<Character> = [
        "\u{0303}", "\u{032A}", "\u{0329}", "\u{031F}", "\u{0325}",
        "\u{02D0}", "\u{02B0}", "\u{0361}",
    ]

    static func normalize(_ ipa: String) -> String {
        var out = ""
        for character in ipa {
            if dropped.contains(character) { continue }
            if let replacement = substitutions[character] {
                out += replacement
            } else {
                out.append(character)
            }
        }
        return out.isEmpty ? ipa : out
    }

    /// Picks the installed voice whose phonetics are closest to the evolved
    /// inventory: a CV-heavy language with taps sounds Japanese, a language
    /// with front rounded vowels sounds French, and so on.
    static func bestVoiceLanguage(for ipa: String) -> String {
        if ipa.contains("ɯ") || ipa.contains("ɾ") || ipa.contains("ç") {
            return "ja-JP"
        }
        if ipa.contains("ø") || ipa.contains("y") || ipa.contains("œ")
            || ipa.contains("\u{0303}") {
            return "fr-FR"
        }
        if ipa.contains("ð") || ipa.contains("θ") || ipa.contains("ɹ") {
            return "en-US"
        }
        return "it-IT"  // five-vowel, consonant-light: a neutral default
    }
}

/// Speaks translated sentences and writes them to disk.
@MainActor
final class SpeechController: NSObject, ObservableObject {
    @Published private(set) var isSpeaking = false
    @Published var lastError: String?

    private let synthesizer = AVSpeechSynthesizer()

    override init() {
        super.init()
        synthesizer.delegate = self
    }

    static var availableVoiceLanguages: [String] {
        Array(Set(AVSpeechSynthesisVoice.speechVoices().map { $0.language })).sorted()
    }

    func speak(plan: PronunciationPlan) {
        stop()
        let utterance = Self.utterance(for: plan)
        isSpeaking = true
        synthesizer.speak(utterance)
    }

    func stop() {
        if synthesizer.isSpeaking {
            synthesizer.stopSpeaking(at: .immediate)
        }
        isSpeaking = false
    }

    /// Renders to an audio file instead of the speakers.
    func write(plan: PronunciationPlan, to url: URL) async throws {
        let utterance = Self.utterance(for: plan)
        var file: AVAudioFile?
        var writeError: Error?

        await withCheckedContinuation { (continuation: CheckedContinuation<Void, Never>) in
            var finished = false
            synthesizer.write(utterance) { buffer in
                guard let pcm = buffer as? AVAudioPCMBuffer else { return }
                if pcm.frameLength == 0 {
                    // A zero-length buffer marks the end of the stream.
                    if !finished {
                        finished = true
                        continuation.resume()
                    }
                    return
                }
                do {
                    if file == nil {
                        file = try AVAudioFile(forWriting: url,
                                               settings: pcm.format.settings)
                    }
                    try file?.write(from: pcm)
                } catch {
                    writeError = error
                }
            }
        }
        if let writeError { throw writeError }
    }

    /// Builds the utterance: each word carries its IPA as a phonetic
    /// transcription attribute, so the synthesizer pronounces the invented
    /// language instead of spelling it out.
    private static func utterance(for plan: PronunciationPlan) -> AVSpeechUtterance {
        let spoken = plan.words.joined(separator: " ")
        let attributed = NSMutableAttributedString(string: spoken)
        let key = NSAttributedString.Key(rawValue: AVSpeechSynthesisIPANotationAttribute)

        var location = 0
        for word in plan.words {
            let length = (word as NSString).length
            if length > 0 {
                attributed.addAttribute(key, value: word,
                                        range: NSRange(location: location, length: length))
            }
            location += length + 1  // + the separating space
        }

        let utterance = AVSpeechUtterance(attributedString: attributed)
        if let voice = AVSpeechSynthesisVoice(language: plan.voiceLanguage) {
            utterance.voice = voice
        }
        let span = Double(AVSpeechUtteranceMaximumSpeechRate - AVSpeechUtteranceMinimumSpeechRate)
        utterance.rate = AVSpeechUtteranceMinimumSpeechRate
            + Float(max(0, min(1, plan.rate)) * span)
        utterance.pitchMultiplier = Float(max(0.5, min(2.0, plan.pitch)))
        utterance.postUtteranceDelay = 0.1
        return utterance
    }
}

extension SpeechController: AVSpeechSynthesizerDelegate {
    nonisolated func speechSynthesizer(_ synthesizer: AVSpeechSynthesizer,
                                       didFinish utterance: AVSpeechUtterance) {
        Task { @MainActor in self.isSpeaking = false }
    }

    nonisolated func speechSynthesizer(_ synthesizer: AVSpeechSynthesizer,
                                       didCancel utterance: AVSpeechUtterance) {
        Task { @MainActor in self.isSpeaking = false }
    }
}

/// Asks Claude how the sentence should sound. Falls back to the local plan on
/// any failure, so the speak button always does something.
struct PronunciationPlanner {
    let languageName: String
    let inventoryDescription: String

    private var systemPrompt: String {
        """
        You are a phonetician preparing an invented language for a \
        text-to-speech voice. You are given the IPA of one sentence. Return a \
        plan for pronouncing it.

        - `voiceLanguage` is a BCP-47 tag of a real language whose phonetics \
          come closest to this inventory, so the voice's phoneme set can carry \
          the sentence. Prefer widely installed voices (en-US, ja-JP, it-IT, \
          es-ES, fr-FR, de-DE, ru-RU, ko-KR, zh-CN, pt-BR).
        - `words` repeats the sentence word by word in IPA, replacing any \
          segment the chosen voice cannot articulate with its nearest \
          equivalent, and keeping stress marks where they help. Do not add, \
          drop or reorder words.
        - `rate` (0–1) and `pitch` (0.5–2) should suit the language's rhythm.
        - `notes` is one short sentence, in Japanese, explaining the choice.
        """
    }

    private var schema: [String: Any] {
        [
            "type": "object",
            "additionalProperties": false,
            "required": ["voiceLanguage", "words", "rate", "pitch", "notes"],
            // Numeric bounds are unsupported by the structured-output
            // validator; the ranges are stated in the prompt and clamped
            // when the utterance is built.
            "properties": [
                "voiceLanguage": ["type": "string"],
                "words": ["type": "array", "items": ["type": "string"]],
                "rate": ["type": "number", "description": "0.0-1.0"],
                "pitch": ["type": "number", "description": "0.5-2.0"],
                "notes": ["type": "string"],
            ],
        ]
    }

    func plan(forIPA ipa: String, using client: ClaudeClient) async throws -> PronunciationPlan {
        let prompt = """
        Language: \(languageName)
        Phoneme inventory: \(inventoryDescription)
        Sentence (IPA): \(ipa)
        """
        var plan: PronunciationPlan = try await client.structured(
            system: systemPrompt,
            user: prompt,
            schema: schema,
            maxTokens: 1024
        )
        if plan.words.isEmpty {
            plan.words = ipa.split(separator: " ").map(String.init)
        }
        return plan
    }
}
