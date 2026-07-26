import LangBridge
import SwiftUI

/// Vocabulary evolution table (PRD 21): each meaning shown at generation 0
/// and at the scrubber position; searchable and sortable. Selecting a word
/// opens its full derivation history (PRD 22).
struct VocabularyView: View {
    @EnvironmentObject private var store: SimulationStore
    @State private var sortOrder = [KeyPathComparator(\WordRowModel.gloss)]

    struct WordRowModel: Identifiable {
        let id: UInt32
        let gloss: String
        let initial: String
        let current: String
    }

    private var rows: [WordRowModel] {
        let raw = store.bridge.words(
            language: store.selectedLanguage,
            generationA: 0,
            generationB: store.generation)
        var models = raw.map {
            WordRowModel(id: $0.meaning, gloss: $0.gloss,
                         initial: $0.formA, current: $0.formB)
        }
        if !store.searchText.isEmpty {
            let query = store.searchText.lowercased()
            models = models.filter {
                $0.gloss.lowercased().contains(query)
                    || $0.current.lowercased().contains(query)
                    || $0.initial.lowercased().contains(query)
            }
        }
        return models.sorted(using: sortOrder)
    }

    var body: some View {
        VStack(spacing: 0) {
            Table(rows, selection: selectionBinding, sortOrder: $sortOrder) {
                TableColumn("Meaning", value: \.gloss)
                TableColumn("Generation 0", value: \.initial) {
                    Text($0.initial).font(.system(.body, design: .monospaced))
                }
                TableColumn("Generation \(store.generation)", value: \.current) {
                    Text($0.current).font(.system(.body, design: .monospaced))
                }
            }
            .searchable(text: $store.searchText, placement: .toolbar,
                        prompt: "Search meaning or form")

            if let meaning = store.selectedMeaning {
                Divider()
                WordDetailView(meaning: meaning)
                    .frame(height: 240)
            }
        }
    }

    private var selectionBinding: Binding<UInt32?> {
        Binding(get: { store.selectedMeaning },
                set: { store.selectedMeaning = $0 })
    }
}
