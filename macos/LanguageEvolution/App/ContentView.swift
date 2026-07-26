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
                        Picker("Language", selection: $store.selectedLanguage) {
                            ForEach(store.aliveLanguageIds, id: \.self) { id in
                                Text(store.bridge.languageName(id)).tag(id)
                            }
                        }
                        .frame(minWidth: 160)
                    }
                    Button {
                        store.showConfig = true
                    } label: {
                        Label("Run", systemImage: "play.fill")
                    }
                }
            }
        }
        .sheet(isPresented: $store.showConfig) {
            ConfigSheet()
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
        }
    }

    private var emptyState: some View {
        VStack(spacing: 12) {
            Image(systemName: "globe")
                .font(.system(size: 44))
                .foregroundStyle(.secondary)
            Text("No simulation yet")
                .font(.title2)
            Text("Run the bundled Proto-X demo or configure your own simulation.")
                .foregroundStyle(.secondary)
            Button("Run Simulation…") { store.showConfig = true }
                .keyboardShortcut(.defaultAction)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}
