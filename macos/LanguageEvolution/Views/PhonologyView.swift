import LangBridge
import SwiftUI

/// Phoneme inventory at the scrubber position (PRD 24), with the most recent
/// +/- changes highlighted.
struct PhonologyView: View {
    @EnvironmentObject private var store: SimulationStore

    private var inventory: LEPhonemeInventory? {
        store.bridge.phonemes(at: store.generation,
                              language: store.selectedLanguage)
    }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 18) {
                Text("Phoneme inventory at generation \(store.generation)")
                    .font(.title2)

                if let inv = inventory {
                    section("Consonants", symbols: inv.consonants,
                            added: Set(inv.added), removed: [])
                    section("Vowels", symbols: inv.vowels,
                            added: Set(inv.added), removed: [])

                    if !inv.added.isEmpty || !inv.removed.isEmpty {
                        VStack(alignment: .leading, spacing: 6) {
                            Text("Latest changes").font(.headline)
                            HStack(spacing: 8) {
                                ForEach(inv.added, id: \.self) { sym in
                                    Text("+ /\(sym)/")
                                        .foregroundStyle(.green)
                                        .font(.system(.body, design: .monospaced))
                                }
                                ForEach(inv.removed, id: \.self) { sym in
                                    Text("− /\(sym)/")
                                        .foregroundStyle(.red)
                                        .font(.system(.body, design: .monospaced))
                                }
                            }
                        }
                    }
                }
                Spacer()
            }
            .padding()
            .frame(maxWidth: .infinity, alignment: .leading)
        }
    }

    @ViewBuilder
    private func section(_ title: String, symbols: [String],
                         added: Set<String>, removed: Set<String>) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(title).font(.headline)
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 52))],
                      alignment: .leading, spacing: 8) {
                ForEach(symbols, id: \.self) { sym in
                    Text("/\(sym)/")
                        .font(.system(.title3, design: .monospaced))
                        .padding(.vertical, 4)
                        .padding(.horizontal, 8)
                        .background(
                            RoundedRectangle(cornerRadius: 6)
                                .fill(added.contains(sym)
                                      ? Color.green.opacity(0.18)
                                      : Color.gray.opacity(0.12)))
                }
            }
        }
    }
}
