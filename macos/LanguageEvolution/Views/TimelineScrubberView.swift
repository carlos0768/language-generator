import SwiftUI

/// Global timeline (PRD 26): scrubbing updates vocabulary, grammar, phoneme
/// inventory, and the family tree simultaneously.
struct TimelineScrubberView: View {
    @EnvironmentObject private var store: SimulationStore

    var body: some View {
        HStack(spacing: 12) {
            Text("Generation")
                .foregroundStyle(.secondary)
            Slider(
                value: $store.currentGeneration,
                in: 0...Double(max(store.generations, 1))
            ) { _ in
                store.ensureValidSelection()
            }
            Text("\(store.generation)")
                .font(.system(.body, design: .monospaced))
                .frame(minWidth: 56, alignment: .trailing)
            Stepper("", value: $store.currentGeneration,
                    in: 0...Double(max(store.generations, 1)), step: 1)
                .labelsHidden()
                .onChange(of: store.currentGeneration) { _ in
                    store.ensureValidSelection()
                }
        }
    }
}
