import Foundation

/// Errors surfaced to the UI in the app's language.
enum ClaudeError: LocalizedError {
    case missingKey
    case http(status: Int, message: String)
    case emptyResponse
    case badJSON(String)

    var errorDescription: String? {
        switch self {
        case .missingKey:
            return "Claude APIキーが設定されていません（設定で入力してください）"
        case let .http(status, message):
            return "Claude API エラー (HTTP \(status)): \(message)"
        case .emptyResponse:
            return "Claude から応答がありませんでした"
        case let .badJSON(detail):
            return "Claude の応答を解釈できませんでした: \(detail)"
        }
    }
}

/// Minimal Claude client speaking the Messages API directly.
///
/// Swift has no official Anthropic SDK, so this is raw HTTPS against
/// `POST /v1/messages`. Every call here asks for a JSON object matching a
/// schema (`output_config.format`) — the model is never asked for prose, and
/// never for target-language text.
struct ClaudeClient {
    /// The most capable current model; the semantic analysis this app needs is
    /// worth it, and one call per translation is cheap.
    static let model = "claude-opus-5"
    private static let endpoint = URL(string: "https://api.anthropic.com/v1/messages")!
    private static let apiVersion = "2023-06-01"

    private let apiKey: String
    private let session: URLSession

    init(apiKey: String, session: URLSession = .shared) {
        self.apiKey = apiKey
        self.session = session
    }

    /// Creates a client from the stored key, or nil if the user has not set one.
    static func fromKeychain(session: URLSession = .shared) -> ClaudeClient? {
        guard let key = APIKeyStore.load(.claude) else { return nil }
        return ClaudeClient(apiKey: key, session: session)
    }

    /// Sends one request and decodes the response as `T`, constrained by
    /// `schema` so the reply is always a JSON object of the expected shape.
    func structured<T: Decodable>(
        system: String,
        user: String,
        schema: [String: Any],
        maxTokens: Int = 2048,
        as type: T.Type = T.self
    ) async throws -> T {
        // The concept inventory runs to thousands of lines and is identical
        // for every sentence translated from the same language state, so the
        // system prompt is cached rather than re-billed per request.
        let systemBlocks: [[String: Any]] = [[
            "type": "text",
            "text": system,
            "cache_control": ["type": "ephemeral"],
        ]]
        let body: [String: Any] = [
            "model": Self.model,
            "max_tokens": maxTokens,
            "system": systemBlocks,
            "output_config": [
                "format": ["type": "json_schema", "schema": schema],
                "effort": "medium",
            ],
            "messages": [["role": "user", "content": user]],
        ]

        var request = URLRequest(url: Self.endpoint)
        request.httpMethod = "POST"
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        request.setValue(apiKey, forHTTPHeaderField: "x-api-key")
        request.setValue(Self.apiVersion, forHTTPHeaderField: "anthropic-version")
        request.httpBody = try JSONSerialization.data(withJSONObject: body)
        request.timeoutInterval = 60

        let (data, response) = try await session.data(for: request)
        guard let http = response as? HTTPURLResponse else {
            throw ClaudeError.emptyResponse
        }
        guard (200..<300).contains(http.statusCode) else {
            throw ClaudeError.http(status: http.statusCode,
                                   message: Self.errorMessage(from: data))
        }

        let text = try Self.textContent(of: data)
        guard let payload = text.data(using: .utf8) else {
            throw ClaudeError.emptyResponse
        }
        do {
            return try JSONDecoder().decode(T.self, from: payload)
        } catch {
            throw ClaudeError.badJSON(text)
        }
    }

    /// Concatenates the `text` blocks of a Messages API response.
    private static func textContent(of data: Data) throws -> String {
        guard
            let root = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
            let content = root["content"] as? [[String: Any]]
        else {
            throw ClaudeError.emptyResponse
        }
        let text = content
            .filter { $0["type"] as? String == "text" }
            .compactMap { $0["text"] as? String }
            .joined()
        if text.isEmpty { throw ClaudeError.emptyResponse }
        return text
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
