import LangBridge
import SwiftUI

/// Side-by-side comparison of two languages (PRD 27): vocabulary and grammar
/// at the scrubber position.
struct ComparisonView: View {
    @EnvironmentObject private var store: SimulationStore

    private struct CompareRow: Identifiable {
        let id: UInt32
        let gloss: String
        let left: String
        let right: String
    }

    private var rows: [CompareRow] {
        let left = store.bridge.words(language: store.comparisonLeft,
                                      generationA: 0,
                                      generationB: store.generation)
        let right = store.bridge.words(language: store.comparisonRight,
                                       generationA: 0,
                                       generationB: store.generation)
        var byMeaning: [UInt32: String] = [:]
        for row in right { byMeaning[row.meaning] = row.formB }
        return left.map {
            CompareRow(id: $0.meaning, gloss: $0.gloss, left: $0.formB,
                       right: byMeaning[$0.meaning] ?? "—")
        }
    }

    var body: some View {
        VStack(spacing: 0) {
            HStack {
                languagePicker("Left", selection: $store.comparisonLeft)
                Spacer()
                Text("Generation \(store.generation)")
                    .foregroundStyle(.secondary)
                Spacer()
                languagePicker("Right", selection: $store.comparisonRight)
            }
            .padding()

            Table(rows) {
                // No sortOrder on this table, so columns must be
                // content-only (value: columns require a sortable table).
                TableColumn("Meaning") { Text($0.gloss) }
                TableColumn(store.bridge.languageName(store.comparisonLeft)) {
                    Text($0.left).font(.system(.body, design: .monospaced))
                }
                TableColumn(store.bridge.languageName(store.comparisonRight)) {
                    Text($0.right).font(.system(.body, design: .monospaced))
                }
            }

            Divider()
            grammarComparison
                .padding()
        }
    }

    private func languagePicker(_ label: String,
                                selection: Binding<UInt32>) -> some View {
        Picker(label, selection: selection) {
            ForEach(store.allLanguageIds, id: \.self) { id in
                Text(store.bridge.languageName(id)).tag(id)
            }
        }
        .frame(maxWidth: 220)
    }

    @ViewBuilder
    private var grammarComparison: some View {
        let left = store.bridge.grammar(at: store.generation,
                                        language: store.comparisonLeft)
        let right = store.bridge.grammar(at: store.generation,
                                         language: store.comparisonRight)
        Grid(alignment: .leading, horizontalSpacing: 24, verticalSpacing: 6) {
            GridRow {
                Text("").gridColumnAlignment(.leading)
                Text(store.bridge.languageName(store.comparisonLeft))
                    .font(.headline)
                Text(store.bridge.languageName(store.comparisonRight))
                    .font(.headline)
            }
            GridRow {
                Text("Word order").foregroundStyle(.secondary)
                Text(left?.wordOrder ?? "—")
                Text(right?.wordOrder ?? "—")
            }
            GridRow {
                Text("Cases").foregroundStyle(.secondary)
                Text(left.map { "\($0.caseCount)" } ?? "—")
                Text(right.map { "\($0.caseCount)" } ?? "—")
            }
            GridRow {
                Text("Articles").foregroundStyle(.secondary)
                Text(left?.articles ?? "—")
                Text(right?.articles ?? "—")
            }
            GridRow {
                Text("Tense").foregroundStyle(.secondary)
                Text(left?.tense ?? "—")
                Text(right?.tense ?? "—")
            }
            GridRow {
                Text("Genders").foregroundStyle(.secondary)
                Text(left.map { "\($0.genders)" } ?? "—")
                Text(right.map { "\($0.genders)" } ?? "—")
            }
        }
    }
}
