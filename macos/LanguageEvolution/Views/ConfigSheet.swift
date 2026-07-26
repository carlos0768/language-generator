import SwiftUI

/// Simulation configuration (PRD 17): duration, seed, intensities, branching.
struct ConfigSheet: View {
    @EnvironmentObject private var store: SimulationStore
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            Text("シミュレーションを実行")
                .font(.title2)
                .padding()

            Form {
                Section("ソース言語") {
                    Picker("進化させる言語", selection: $store.config.sourceLanguage) {
                        ForEach(SourceLanguage.allCases) { source in
                            Text(source.label).tag(source)
                        }
                    }
                }
                Section("シミュレーション") {
                    TextField("ランダムシード", text: $store.config.seed)
                    HStack {
                        Slider(value: $store.config.generations,
                               in: 50...2000, step: 50) {
                            Text("世代数")
                        }
                        Text("\(Int(store.config.generations))")
                            .frame(width: 50, alignment: .trailing)
                            .font(.system(.body, design: .monospaced))
                    }
                    Toggle("変化の説明文を日本語で生成",
                           isOn: $store.config.japaneseDescriptions)
                }
                Section("変化の強度") {
                    rateSlider("音変化", $store.config.soundChangeRate)
                    rateSlider("文法変化", $store.config.grammarChangeRate)
                    rateSlider("語彙置換",
                               $store.config.lexicalReplacementRate)
                }
                Section("言語分岐") {
                    Toggle("子孫言語に分岐させる",
                           isOn: $store.config.enableBranching)
                    if store.config.enableBranching {
                        HStack {
                            Slider(value: $store.config.maxLanguages,
                                   in: 2...10, step: 1) {
                                Text("最大言語数")
                            }
                            Text("\(Int(store.config.maxLanguages))")
                                .frame(width: 30, alignment: .trailing)
                        }
                    }
                }
            }
            .formStyle(.grouped)

            HStack {
                Spacer()
                Button("キャンセル") { dismiss() }
                    .keyboardShortcut(.cancelAction)
                Button("実行") {
                    store.runSimulation()
                    dismiss()
                }
                .keyboardShortcut(.defaultAction)
                .buttonStyle(.borderedProminent)
            }
            .padding()
        }
        .frame(width: 460, height: 560)
    }

    private func rateSlider(_ label: String,
                            _ value: Binding<Double>) -> some View {
        HStack {
            Slider(value: value, in: 0...3) { Text(label) }
            Text(String(format: "%.1f", value.wrappedValue))
                .frame(width: 36, alignment: .trailing)
                .font(.system(.body, design: .monospaced))
        }
    }
}
