import SwiftUI

/// Where API keys are entered. Keys go straight to the login keychain and are
/// never written anywhere else; leaving everything empty keeps the app
/// entirely offline.
struct SettingsSheet: View {
    @EnvironmentObject private var store: SimulationStore
    @Environment(\.dismiss) private var dismiss

    @State private var claudeKey = ""
    @State private var azureKey = ""
    @State private var azureRegion = ""
    @State private var openaiKey = ""
    @State private var status: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("AI設定")
                .font(.title2)

            VStack(alignment: .leading, spacing: 6) {
                Text("Claude APIキー（意味解析）")
                    .font(.headline)
                SecureField("sk-ant-...", text: $claudeKey)
                    .textFieldStyle(.roundedBorder)
                Text("「Claudeで意味解析」モードで、任意の文を意味グラフに変換します。"
                     + "語彙にない語は借用語として申告され、勝手な置き換えはしません。")
                    .font(.caption)
                    .foregroundStyle(.secondary)
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("Azure Speech キー（音声・推奨）")
                    .font(.headline)
                HStack {
                    SecureField("キー", text: $azureKey)
                        .textFieldStyle(.roundedBorder)
                    TextField("リージョン (例: japaneast)", text: $azureRegion)
                        .textFieldStyle(.roundedBorder)
                        .frame(width: 170)
                }
                Text("SSMLの <phoneme alphabet=\"ipa\"> に対応したニューラルTTS。訳文のIPAを"
                     + "そのまま発音するので、進化した音が忠実に聞けます。"
                     + "「Claudeで意味解析」モードのときに使われます。")
                    .font(.caption)
                    .foregroundStyle(.secondary)
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("OpenAI APIキー（音声・代替）")
                    .font(.headline)
                SecureField("sk-...", text: $openaiKey)
                    .textFieldStyle(.roundedBorder)
                Text("gpt-4o-mini-tts はテキスト入力のみのため、発音は指示による近似に"
                     + "なります。Azure未設定時のフォールバック（Claudeモード時のみ）です。")
                    .font(.caption)
                    .foregroundStyle(.secondary)
            }

            GroupBox("音声バックエンドの優先順位") {
                VStack(alignment: .leading, spacing: 4) {
                    Label("1. Azure — IPA駆動＋自然（発音を忠実に再現）",
                          systemImage: "1.circle")
                    Label("2. OpenAI — 自然だが発音は近似", systemImage: "2.circle")
                    Label("3. macOSローカル — IPA駆動・オフライン（機械的な声）",
                          systemImage: "3.circle")
                    Text("「AIなし」モードでは通信を行わないため、常に 3 が使われます。")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                    Divider()
                    Label("訳文そのもの（語形・語順・文法）は常にC++エンジンが生成します",
                          systemImage: "lock.shield")
                        .foregroundStyle(.secondary)
                }
                .font(.callout)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(6)
            }

            Text("キーはログインキーチェーンにのみ保存されます。すべて未設定でも、"
                 + "翻訳と音声はローカル処理で動作します。")
                .font(.caption)
                .foregroundStyle(.secondary)

            if let status {
                Text(status)
                    .font(.callout)
                    .foregroundStyle(.secondary)
            }

            HStack {
                Button("すべて削除", role: .destructive) {
                    for key in APIKeyStore.Key.allCases { APIKeyStore.remove(key) }
                    claudeKey = ""
                    azureKey = ""
                    azureRegion = ""
                    openaiKey = ""
                    status = "すべてのキーを削除しました。"
                }
                Spacer()
                Button("閉じる") { dismiss() }
                Button("保存") {
                    // The region becomes the host of the request that carries
                    // the Azure key, so a malformed one is rejected here rather
                    // than stored and used.
                    let region = azureRegion
                        .trimmingCharacters(in: .whitespacesAndNewlines)
                        .lowercased()
                    guard region.isEmpty || AzureSpeech.isValidRegion(region) else {
                        status = "Azureのリージョン名が不正です"
                            + "（英小文字と数字のみ、例: japaneast）。"
                        return
                    }
                    azureRegion = region

                    let results = [
                        APIKeyStore.save(claudeKey, for: .claude),
                        APIKeyStore.save(azureKey, for: .azureKey),
                        APIKeyStore.save(region, for: .azureRegion),
                        APIKeyStore.save(openaiKey, for: .openai),
                    ]
                    status = results.allSatisfy { $0 }
                        ? "保存しました。"
                        : "キーチェーンに保存できませんでした。"
                }
                .keyboardShortcut(.defaultAction)
            }
        }
        .padding(20)
        .frame(width: 520)
        .onAppear {
            claudeKey = APIKeyStore.load(.claude) ?? ""
            azureKey = APIKeyStore.load(.azureKey) ?? ""
            azureRegion = APIKeyStore.load(.azureRegion) ?? ""
            openaiKey = APIKeyStore.load(.openai) ?? ""
        }
    }
}
