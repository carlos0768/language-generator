import LangBridge
import SwiftUI

/// Grammar evolution (PRD 23): the state at the scrubber position plus the
/// historical snapshots with causal explanations.
struct GrammarView: View {
    @EnvironmentObject private var store: SimulationStore

    private var current: LEGrammarInfo? {
        store.bridge.grammar(at: store.generation,
                             language: store.selectedLanguage)
    }

    private struct SnapshotModel: Identifiable {
        let id: Int
        let info: LEGrammarInfo
    }

    private var history: [SnapshotModel] {
        Array(store.bridge.grammarTimeline(language: store.selectedLanguage,
                                           upTo: store.generation)
            .enumerated()
            .map { SnapshotModel(id: $0.offset, info: $0.element) }
            .reversed())
    }

    var body: some View {
        HSplitView {
            // Current state.
            VStack(alignment: .leading, spacing: 10) {
                Text("第\(store.generation)世代")
                    .font(.title2)
                if let g = current {
                    grammarGrid(g)
                } else {
                    Text("文法情報がありません")
                        .foregroundStyle(.secondary)
                }
                Spacer()
            }
            .padding()
            .frame(minWidth: 280, maxWidth: 360, maxHeight: .infinity,
                   alignment: .topLeading)

            // History with explanations.
            List(history) { snapshot in
                VStack(alignment: .leading, spacing: 4) {
                    HStack {
                        Text("第\(snapshot.info.generation)世代")
                            .font(.headline)
                        Spacer()
                        Text("\(snapshot.info.wordOrder)・格 \(snapshot.info.caseCount)・冠詞: \(snapshot.info.articles)")
                            .foregroundStyle(.secondary)
                            .font(.callout)
                    }
                    if !snapshot.info.explanation.isEmpty {
                        Text(snapshot.info.explanation)
                            .font(.callout)
                            .foregroundStyle(.secondary)
                            .fixedSize(horizontal: false, vertical: true)
                    }
                }
                .padding(.vertical, 4)
            }
            .frame(minWidth: 380)
        }
    }

    @ViewBuilder
    private func grammarGrid(_ g: LEGrammarInfo) -> some View {
        Grid(alignment: .leading, horizontalSpacing: 16, verticalSpacing: 8) {
            GridRow {
                Text("語順").foregroundStyle(.secondary)
                Text(g.wordOrder).font(.system(.body, design: .monospaced))
            }
            GridRow {
                Text("格").foregroundStyle(.secondary)
                VStack(alignment: .leading) {
                    Text("\(g.caseCount)")
                    if !g.caseNames.isEmpty {
                        Text(g.caseNames)
                            .font(.callout)
                            .foregroundStyle(.secondary)
                            .fixedSize(horizontal: false, vertical: true)
                    }
                }
            }
            GridRow {
                Text("冠詞").foregroundStyle(.secondary)
                Text(g.articles)
            }
            GridRow {
                Text("時制").foregroundStyle(.secondary)
                Text(g.tense)
            }
            GridRow {
                Text("性").foregroundStyle(.secondary)
                Text("\(g.genders)")
            }
        }
    }
}
