import Foundation

enum AzureError: LocalizedError {
    case http(status: Int, message: String)
    case emptyAudio
    case invalidRegion(String)

    var errorDescription: String? {
        switch self {
        case let .http(status, message):
            return "Azure Speech エラー (HTTP \(status)): \(message)"
        case .emptyAudio:
            return "Azure Speech から音声が返りませんでした"
        case let .invalidRegion(region):
            return "Azure Speech のリージョン名が不正です: 「\(region)」"
                + "（英小文字と数字のみ、例: japaneast）"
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
        let stored = (APIKeyStore.load(.azureRegion) ?? "")
            .trimmingCharacters(in: .whitespacesAndNewlines)
            .lowercased()
        let region = stored.isEmpty ? "eastus" : stored
        return AzureSpeech(apiKey: key, region: region, session: session)
    }

    /// Azure region ids are lowercase alphanumeric — "japaneast", "eastus2".
    ///
    /// The region is free text typed by the user and it becomes the *host* of
    /// the request that carries the subscription key, so it is validated
    /// rather than interpolated: a value like `attacker.com/` would otherwise
    /// produce `https://attacker.com/.tts.speech.microsoft.com/...` and hand
    /// the key to a host of the attacker's choosing.
    static func isValidRegion(_ region: String) -> Bool {
        guard (1...32).contains(region.count) else { return false }
        return region.unicodeScalars.allSatisfy { scalar in
            ("a"..."z").contains(scalar) || ("0"..."9").contains(scalar)
        }
    }

    /// The synthesis endpoint for this client's region. Throws instead of
    /// force-unwrapping, so a malformed region is a surfaced error (and a
    /// fallback to the next backend) rather than a crash.
    private func endpointURL() throws -> URL {
        guard Self.isValidRegion(region) else {
            throw AzureError.invalidRegion(region)
        }
        var components = URLComponents()
        components.scheme = "https"
        components.host = "\(region).tts.speech.microsoft.com"
        components.path = "/cognitiveservices/v1"
        guard let url = components.url else {
            throw AzureError.invalidRegion(region)
        }
        return url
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
        xml:lang="\(Self.escapeXML(voiceLocale))">\
        <voice name="\(Self.escapeXML(voice))">\
        <prosody rate="-10%">\(words)</prosody></voice></speak>
        """

        let url = try endpointURL()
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
