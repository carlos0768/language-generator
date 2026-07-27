import Foundation

enum AzureError: LocalizedError {
    case http(status: Int, message: String)
    case emptyAudio

    var errorDescription: String? {
        switch self {
        case let .http(status, message):
            return "Azure Speech エラー (HTTP \(status)): \(message)"
        case .emptyAudio:
            return "Azure Speech から音声が返りませんでした"
        }
    }
}

/// Neural text-to-speech that is actually *driven by the pronunciation*:
/// Azure Speech accepts SSML `<phoneme alphabet="ipa">`, so every word is
/// synthesized from the engine's IPA segment by segment — not from spelling,
/// not from an instruction-following approximation.
struct AzureSpeech {
    let apiKey: String
    let region: String
    var session: URLSession = .shared

    static func fromKeychain(session: URLSession = .shared) -> AzureSpeech? {
        guard let key = APIKeyStore.load(.azureKey) else { return nil }
        let region = APIKeyStore.load(.azureRegion) ?? "eastus"
        return AzureSpeech(apiKey: key, region: region, session: session)
    }

    /// Neural voices whose phoneme sets best carry each inventory flavour.
    static func voice(forLocale locale: String) -> String {
        switch locale {
        case "ja-JP": return "ja-JP-NanamiNeural"
        case "fr-FR": return "fr-FR-DeniseNeural"
        case "en-US": return "en-US-JennyNeural"
        case "de-DE": return "de-DE-KatjaNeural"
        case "es-ES": return "es-ES-ElviraNeural"
        default: return "it-IT-ElsaNeural"
        }
    }

    /// Synthesizes one sentence. `ipaWords` are the engine's per-word IPA
    /// forms; each becomes a `<phoneme>` element, so the voice reads the
    /// transcription, not the letters. Returns MP3 data.
    func synthesize(ipaWords: [String], voiceLocale: String) async throws -> Data {
        let voice = Self.voice(forLocale: voiceLocale)
        let words = ipaWords
            .map { word -> String in
                let escaped = Self.escapeXML(word)
                return "<phoneme alphabet=\"ipa\" ph=\"\(escaped)\">\(escaped)</phoneme>"
            }
            .joined(separator: " ")

        let ssml = """
        <speak version="1.0" xmlns="http://www.w3.org/2001/10/synthesis" \
        xml:lang="\(voiceLocale)"><voice name="\(voice)">\
        <prosody rate="-10%">\(words)</prosody></voice></speak>
        """

        let url = URL(string:
            "https://\(region).tts.speech.microsoft.com/cognitiveservices/v1")!
        var request = URLRequest(url: url)
        request.httpMethod = "POST"
        request.setValue(apiKey, forHTTPHeaderField: "Ocp-Apim-Subscription-Key")
        request.setValue("application/ssml+xml", forHTTPHeaderField: "Content-Type")
        request.setValue("audio-24khz-96kbitrate-mono-mp3",
                         forHTTPHeaderField: "X-Microsoft-OutputFormat")
        request.setValue("LanguageEvolutionSimulator",
                         forHTTPHeaderField: "User-Agent")
        request.httpBody = Data(ssml.utf8)
        request.timeoutInterval = 60

        let (data, response) = try await session.data(for: request)
        guard let http = response as? HTTPURLResponse else {
            throw AzureError.emptyAudio
        }
        guard (200..<300).contains(http.statusCode) else {
            let message = String(data: data, encoding: .utf8) ?? "(no body)"
            throw AzureError.http(status: http.statusCode, message: message)
        }
        guard !data.isEmpty else { throw AzureError.emptyAudio }
        return data
    }

    private static func escapeXML(_ s: String) -> String {
        s.replacingOccurrences(of: "&", with: "&amp;")
            .replacingOccurrences(of: "<", with: "&lt;")
            .replacingOccurrences(of: ">", with: "&gt;")
            .replacingOccurrences(of: "\"", with: "&quot;")
            .replacingOccurrences(of: "'", with: "&apos;")
    }
}
