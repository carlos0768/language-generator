import AppKit
import LangBridge
import SwiftUI
import UniformTypeIdentifiers

/// The translator panel: type a sentence, pick two points in the family tree,
/// and see what the language says at that moment in its history — with the
/// whole derivation on show.
///
/// `TranslatorModel` lives on the store, so this thin wrapper hands it to a
/// body that observes it directly (a nested observable object does not
/// republish through its owner).
struct TranslatorView: View {
    @EnvironmentObject private var store: SimulationStore

    var body: some View {
        TranslatorBody(model: store.translator)
    }
}

private struct TranslatorBody: View {
    @ObservedObject var model: TranslatorModel
    @EnvironmentObject private var store: SimulationStore

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 16) {
                statePickers
                inputSection
                if let error = model.errorText {
                    Label(error, systemImage: "exclamationmark.triangle")
                        .foregroundStyle(.red)
                        .font(.callout)
                }
                if let notice = model.noticeText {
                    Label(notice, systemImage: "info.circle")
                        .foregroundStyle(.secondary)
                        .font(.callout)
                }
                if let result = model.result, result.ok {
                    outputSection(result)
                    meaningSection(result)
                    if !result.warnings.isEmpty { warningSection(result) }
                    traceSection(result)
                }
            }
            .padding()
        }
        .onAppear { model.syncWithTimeline(store.generation) }
        .onChange(of: store.currentGeneration) { _ in
            model.syncWithTimeline(store.generation)
        }
    }

    // MARK: - Source and target

    private var statePickers: some View {
        GroupBox("翻訳する時点") {
            Grid(alignment: .leading, horizontalSpacing: 12, verticalSpacing: 10) {
                GridRow {
                    Text("原文の言語").gridColumnAlignment(.trailing)
                    languagePicker(selection: $model.source.language)
                    generationField(value: $model.source.generation, enabled: true)
                }
                GridRow {
                    Text("訳文の言語").gridColumnAlignment(.trailing)
                    languagePicker(selection: $model.target.language)
                    generationField(value: $model.target.generation,
                                    enabled: !model.followTimeline)
                }
                GridRow {
                    Color.clear.frame(width: 0, height: 0)
                    Toggle("タイムラインに追従", isOn: Binding(
                        get: { model.followTimeline },
                        set: {
                            model.followTimeline = $0
                            model.syncWithTimeline(store.generation)
                        }))
                        .gridCellColumns(2)
                }
            }
            .padding(6)
        }
    }

    private func languagePicker(selection: Binding<UInt32>) -> some View {
        Picker("", selection: selection) {
            ForEach(store.allLanguageIds, id: \.self) { id in
                Text(store.bridge.languageName(id)).tag(id)
            }
        }
        .labelsHidden()
        .frame(minWidth: 170)
    }

    private func generationField(value: Binding<UInt32>, enabled: Bool) -> some View {
        HStack(spacing: 6) {
            Text("第")
            TextField("", value: Binding(
                get: { Int(value.wrappedValue) },
                set: {
                    value.wrappedValue =
                        UInt32(max(0, min($0, Int(store.generations))))
                }),
                format: .number)
                .frame(width: 70)
                .disabled(!enabled)
            Text("世代")
        }
        .foregroundStyle(enabled ? Color.primary : Color.secondary)
    }

    // MARK: - Input

    private var inputSection: some View {
        GroupBox {
            VStack(alignment: .leading, spacing: 10) {
                TextEditor(text: $model.inputText)
                    .font(.body)
                    .frame(minHeight: 64)
                    .overlay(alignment: .topLeading) {
                        if model.inputText.isEmpty {
                            Text(Self.placeholder)
                                .foregroundStyle(.tertiary)
                                .padding(.horizontal, 5)
                                .padding(.vertical, 8)
                                .allowsHitTesting(false)
                        }
                    }

                HStack {
                    Picker("", selection: $model.mode) {
                        ForEach(AnalysisMode.allCases) { mode in
                            Text(mode.label).tag(mode)
                        }
                    }
                    .labelsHidden()
                    .pickerStyle(.segmented)
                    .frame(width: 320)

                    Button {
                        store.showSettings = true
                    } label: {
                        Image(systemName: "key")
                    }
                    .buttonStyle(.borderless)
                    .help("APIキーを設定（Claude: 意味解析 / OpenAI: 音声）")

                    Spacer()

                    if model.isTranslating { ProgressView().controlSize(.small) }
                    Button("翻訳") {
                        Task { await model.translate(using: store.bridge) }
                    }
                    .keyboardShortcut(.return, modifiers: .command)
                    .disabled(model.inputText.isEmpty || model.isTranslating)
                }

                Text(model.mode.explanation)
                    .font(.caption)
                    .foregroundStyle(.secondary)
            }
            .padding(6)
        }
    }

    private static let placeholder =
        "翻訳したい文を入力（例: 父が水を飲んだ / the father drank the water）。"
        + "進化後の言語の語形をそのまま入力すると、意味を読み取ります。"

    // MARK: - Output

    private func outputSection(_ result: LETranslationResult) -> some View {
        GroupBox("訳文") {
            VStack(alignment: .leading, spacing: 10) {
                Text(result.outputIPA)
                    .font(.system(.title2, design: .serif))
                    .textSelection(.enabled)

                if !result.interlinear.isEmpty {
                    Text(result.interlinear)
                        .font(.system(.callout, design: .monospaced))
                        .textSelection(.enabled)
                }

                HStack(spacing: 12) {
                    SpeakButton(speech: model.speech, disabled: model.isSynthesizing) {
                        Task {
                            await model.speak(languageName: targetLanguageName,
                                              inventory: targetInventory)
                        }
                    }

                    Button {
                        exportAudio()
                    } label: {
                        Label("音声を書き出す…", systemImage: "square.and.arrow.down")
                    }

                    if model.isSynthesizing {
                        ProgressView().controlSize(.small)
                        Text("音声を生成中…")
                            .font(.caption)
                            .foregroundStyle(.secondary)
                    }

                    Spacer()

                    Label(String(format: "確度 %.0f%%", result.confidence * 100),
                          systemImage: "gauge.medium")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }

                if let caption = model.voiceCaption {
                    Text(caption)
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }
            }
            .padding(6)
        }
    }

    private func meaningSection(_ result: LETranslationResult) -> some View {
        GroupBox("意味") {
            Text(result.meaningText)
                .font(.callout)
                .textSelection(.enabled)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(6)
        }
    }

    private func warningSection(_ result: LETranslationResult) -> some View {
        GroupBox("この時代には表現できない情報") {
            VStack(alignment: .leading, spacing: 4) {
                ForEach(Array(result.warnings.enumerated()), id: \.offset) { _, warning in
                    Label(warning, systemImage: "exclamationmark.circle")
                        .font(.callout)
                        .foregroundStyle(.secondary)
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding(6)
        }
    }

    private func traceSection(_ result: LETranslationResult) -> some View {
        DisclosureGroup("翻訳の過程") {
            VStack(alignment: .leading, spacing: 6) {
                ForEach(Array(result.steps.enumerated()), id: \.offset) { _, step in
                    HStack(alignment: .top, spacing: 8) {
                        Text(L10n.translationStage(step.stage))
                            .font(.caption.bold())
                            .frame(width: 78, alignment: .trailing)
                            .foregroundStyle(.secondary)
                        Text(step.detail)
                            .font(.callout)
                            .textSelection(.enabled)
                    }
                }
                if !result.semanticsJSON.isEmpty {
                    DisclosureGroup("意味グラフ (JSON)") {
                        Text(result.semanticsJSON)
                            .font(.system(.caption, design: .monospaced))
                            .textSelection(.enabled)
                            .frame(maxWidth: .infinity, alignment: .leading)
                    }
                }
            }
            .padding(.top, 6)
            .frame(maxWidth: .infinity, alignment: .leading)
        }
    }

    // MARK: - Helpers

    private var targetLanguageName: String {
        store.bridge.languageName(model.target.language)
    }

    private var targetInventory: String {
        guard let inventory = store.bridge.phonemes(at: model.target.generation,
                                                    language: model.target.language)
        else { return "" }
        return (inventory.consonants + inventory.vowels).joined(separator: " ")
    }

    private func exportAudio() {
        let panel = NSSavePanel()
        panel.allowedContentTypes = [UTType.audio]
        panel.nameFieldStringValue = model.exportFilename
        guard panel.runModal() == .OK, let url = panel.url else { return }
        Task {
            await model.exportAudio(to: url,
                                    languageName: targetLanguageName,
                                    inventory: targetInventory)
        }
    }
}

/// Separate view so the button follows the synthesizer's state.
private struct SpeakButton: View {
    @ObservedObject var speech: SpeechController
    var disabled: Bool
    var action: () -> Void

    var body: some View {
        Button {
            if speech.isSpeaking {
                speech.stop()
            } else {
                action()
            }
        } label: {
            Label(speech.isSpeaking ? "停止" : "再生",
                  systemImage: speech.isSpeaking ? "stop.fill" : "speaker.wave.2.fill")
        }
        .disabled(disabled)
    }
}
