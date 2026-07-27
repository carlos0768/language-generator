import Foundation

enum OpenAIError: LocalizedError {
    case http(status: Int, message: String)
    case emptyAudio

    var errorDescription: String? {
        switch self {
        case let .http(status, message):
            return "OpenAI API エラー (HTTP \(status)): \(message)"
        case .emptyAudio:
            return "OpenAI から音声が返りませんでした"
        }
    }
}

/// Neural text-to-speech via OpenAI (`gpt-4o-mini-tts`).
///
/// The engine's output is IPA for a language that does not exist, so the
/// request leans on the model's `instructions` parameter: the input is the
/// IPA itself and the instructions explain how to read it. The returned
/// audio is played (and exported) as-is — nothing else leaves the machine.
struct OpenAISpeech {
    static let model = "gpt-4o-mini-tts"
    private static let endpoint = URL(string: "https://api.openai.com/v1/audio/speech")!

    let apiKey: String
    var session: URLSession = .shared

    static func fromKeychain(session: URLSession = .shared) -> OpenAISpeech? {
        guard let key = APIKeyStore.load(.openai) else { return nil }
        return OpenAISpeech(apiKey: key, session: session)
    }

    /// Synthesizes one sentence of IPA. Returns MP3 data.
    func synthesize(ipa: String, languageName: String,
                    inventory: String) async throws -> Data {
        let instructions = """
        The text is an IPA (International Phonetic Alphabet) transcription of \
        one sentence in a constructed language called "\(languageName)". \
        Pronounce it exactly as the IPA indicates, segment by segment — do \
        not read it as English letters. ɾ is a tapped r, ɯ is an unrounded u, \
        ç is a palatal fricative (German "ich"), ʃ/ʒ/tʃ/dʒ as in English \
        sh/measure/ch/j, ə is schwa, ĩ/ẽ/ã (tilde) are nasalized vowels, \
        ː marks a long vowel. The language's phoneme inventory is: \
        \(inventory). Speak at a measured, natural pace with the flat, even \
        intonation of a fluent speaker reading a simple statement aloud.
        """

        let body: [String: Any] = [
            "model": Self.model,
            "voice": "alloy",
            "input": ipa,
            "instructions": instructions,
            "response_format": "mp3",
        ]

        var request = URLRequest(url: Self.endpoint)
        request.httpMethod = "POST"
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        request.setValue("Bearer \(apiKey)", forHTTPHeaderField: "Authorization")
        request.httpBody = try JSONSerialization.data(withJSONObject: body)
        request.timeoutInterval = 60

        let (data, response) = try await session.data(for: request)
        guard let http = response as? HTTPURLResponse else {
            throw OpenAIError.emptyAudio
        }
        guard (200..<300).contains(http.statusCode) else {
            throw OpenAIError.http(status: http.statusCode,
                                   message: Self.errorMessage(from: data))
        }
        guard !data.isEmpty else { throw OpenAIError.emptyAudio }
        return data
    }

    private static func errorMessage(from data: Data) -> String {
        guard
            let root = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
            let error = root["error"] as? [String: Any],
            let message = error["message"] as? String
        else {
            return String(data: data, encoding: .utf8) ?? "(no body)"
        }
        return message
    }
}
