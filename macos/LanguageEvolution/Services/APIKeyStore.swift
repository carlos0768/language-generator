import Foundation
import Security

/// Stores API keys in the login keychain.
///
/// Keys never touch UserDefaults, a plist, or the log: everything the AI
/// features need is read from here on demand, and translation works without
/// any key at all (see `TranslatorModel`).
enum APIKeyStore {
    /// The services the app can hold a key for.
    enum Key: String, CaseIterable {
        case claude = "anthropic-api-key"       // semantic analysis
        case openai = "openai-api-key"          // speech (text + instructions)
        case azureKey = "azure-speech-key"      // speech (true IPA input)
        case azureRegion = "azure-speech-region"
    }

    private static let service = "com.languageevolution.claude"

    static func load(_ key: Key = .claude) -> String? {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: key.rawValue,
            kSecReturnData as String: true,
            kSecMatchLimit as String: kSecMatchLimitOne,
        ]
        var item: CFTypeRef?
        guard SecItemCopyMatching(query as CFDictionary, &item) == errSecSuccess,
              let data = item as? Data,
              let value = String(data: data, encoding: .utf8),
              !value.isEmpty
        else { return nil }
        return value
    }

    @discardableResult
    static func save(_ value: String, for key: Key = .claude) -> Bool {
        let trimmed = value.trimmingCharacters(in: .whitespacesAndNewlines)
        if trimmed.isEmpty { return remove(key) }

        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: key.rawValue,
        ]
        let attributes: [String: Any] = [
            kSecValueData as String: Data(trimmed.utf8)
        ]
        let status = SecItemUpdate(query as CFDictionary, attributes as CFDictionary)
        if status == errSecSuccess { return true }
        if status == errSecItemNotFound {
            var insert = query
            insert[kSecValueData as String] = Data(trimmed.utf8)
            return SecItemAdd(insert as CFDictionary, nil) == errSecSuccess
        }
        return false
    }

    @discardableResult
    static func remove(_ key: Key = .claude) -> Bool {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: key.rawValue,
        ]
        let status = SecItemDelete(query as CFDictionary)
        return status == errSecSuccess || status == errSecItemNotFound
    }

    static func hasKey(_ key: Key = .claude) -> Bool { load(key) != nil }
}
