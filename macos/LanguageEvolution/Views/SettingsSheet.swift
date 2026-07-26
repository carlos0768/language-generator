import SwiftUI

/// Where the Claude API key is entered. The key goes straight to the keychain
/// and is never written anywhere else; leaving it empty simply keeps the app
/// entirely offline.
struct SettingsSheet: View {
    @EnvironmentObject private var store: SimulationStore
    @Environment(\.dismiss) private var dismiss

    @State private var apiKey = ""
    @State private var status: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("AI設定")
                .font(.title2)

            VStack(alignment: .leading, spacing: 8) {
                Text("Claude APIキー")
                    .font(.headline)
                SecureField("sk-ant-...", text: $apiKey)
                    .textFieldStyle(.roundedBorder)
                Text("キーはログインキーチェーンにのみ保存されます。"
                     + "未設定でも、翻訳と音声はローカル処理で動作します。")
                    .font(.caption)
                    .foregroundStyle(.secondary)
            }

            GroupBox("AIが担当する範囲") {
                VStack(alignment: .leading, spacing: 6) {
                    Label("入力文を意味グラフに変換する（任意の文に対応）",
                          systemImage: "brain")
                    Label("進化した音韻に合う声と発音を選ぶ", systemImage: "waveform")
                    Divider()
                    Label("訳文そのものは常にC++エンジンが生成します",
                          systemImage: "lock.shield")
                        .foregroundStyle(.secondary)
                }
                .font(.callout)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(6)
            }

            if let status {
                Text(status)
                    .font(.callout)
                    .foregroundStyle(.secondary)
            }

            HStack {
                Button("キーを削除", role: .destructive) {
                    APIKeyStore.remove()
                    apiKey = ""
                    status = "キーを削除しました。"
                }
                Spacer()
                Button("閉じる") { dismiss() }
                Button("保存") {
                    if APIKeyStore.save(apiKey) {
                        status = apiKey.isEmpty
                            ? "キーを削除しました。"
                            : "キーを保存しました。"
                    } else {
                        status = "キーチェーンに保存できませんでした。"
                    }
                }
                .keyboardShortcut(.defaultAction)
            }
        }
        .padding(20)
        .frame(width: 460)
        .onAppear { apiKey = APIKeyStore.load() ?? "" }
    }
}
