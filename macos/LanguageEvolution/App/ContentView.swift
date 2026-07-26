import LangBridge
import SwiftUI

/// Main window layout (PRD 20): sidebar sections on the left, the evolution
/// view in the center, and the global timeline scrubber at the bottom.
struct ContentView: View {
    @EnvironmentObject private var store: SimulationStore

    var body: some View {
        NavigationSplitView {
            SidebarView()
                .navigationSplitViewColumnWidth(min: 180, ideal: 200)
        } detail: {
            VStack(spacing: 0) {
                if store.hasResult {
                    detailView
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                    Divider()
                    TimelineScrubberView()
                        .padding(.horizontal)
                        .padding(.vertical, 8)
                } else {
                    emptyState
                }
            }
            .toolbar {
                ToolbarItemGroup {
                    if store.hasResult {
                        Picker("言語", selection: $store.selectedLanguage) {
                            ForEach(store.aliveLanguageIds, id: \.self) { id in
                                Text(store.bridge.languageName(id)).tag(id)
                            }
                        }
                        .frame(minWidth: 160)
                    }
                    Button {
                        store.showConfig = true
                    } label: {
                        Label("実行", systemImage: "play.fill")
                    }
                }
            }
        }
        .sheet(isPresented: $store.showConfig) {
            ConfigSheet()
        }
        .sheet(isPresented: $store.showSettings) {
            SettingsSheet()
        }
    }

    @ViewBuilder
    private var detailView: some View {
        switch store.selectedSection {
        case .vocabulary: VocabularyView()
        case .grammar: GrammarView()
        case .phonology: PhonologyView()
        case .rules: RulesView()
        case .familyTree: FamilyTreeView()
        case .comparison: ComparisonView()
        case .timeline: EventTimelineView()
        case .translator: TranslatorView()
        }
    }

    private var emptyState: some View {
        VStack(spacing: 12) {
            Image(systemName: "globe")
                .font(.system(size: 44))
                .foregroundStyle(.secondary)
            Text("まだシミュレーションがありません")
                .font(.title2)
            Text("日本語・英語・Proto-Xのいずれかを何百世代も進化させてみましょう。")
                .foregroundStyle(.secondary)
            Button("シミュレーションを実行…") { store.showConfig = true }
                .keyboardShortcut(.defaultAction)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}
