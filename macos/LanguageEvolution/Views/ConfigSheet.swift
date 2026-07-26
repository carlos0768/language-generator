import SwiftUI

/// Simulation configuration (PRD 17): duration, seed, intensities, branching.
struct ConfigSheet: View {
    @EnvironmentObject private var store: SimulationStore
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            Text("Run Simulation")
                .font(.title2)
                .padding()

            Form {
                Section("Source") {
                    Text("Proto-X (bundled demo language)")
                        .foregroundStyle(.secondary)
                }
                Section("Simulation") {
                    TextField("Random seed", text: $store.config.seed)
                    HStack {
                        Slider(value: $store.config.generations,
                               in: 50...2000, step: 50) {
                            Text("Generations")
                        }
                        Text("\(Int(store.config.generations))")
                            .frame(width: 50, alignment: .trailing)
                            .font(.system(.body, design: .monospaced))
                    }
                }
                Section("Change intensity") {
                    rateSlider("Sound change", $store.config.soundChangeRate)
                    rateSlider("Grammar change", $store.config.grammarChangeRate)
                    rateSlider("Lexical replacement",
                               $store.config.lexicalReplacementRate)
                }
                Section("Branching") {
                    Toggle("Split into descendant languages",
                           isOn: $store.config.enableBranching)
                    if store.config.enableBranching {
                        HStack {
                            Slider(value: $store.config.maxLanguages,
                                   in: 2...10, step: 1) {
                                Text("Max languages")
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
                Button("Cancel") { dismiss() }
                    .keyboardShortcut(.cancelAction)
                Button("Run") {
                    store.runSimulation()
                    dismiss()
                }
                .keyboardShortcut(.defaultAction)
                .buttonStyle(.borderedProminent)
            }
            .padding()
        }
        .frame(width: 460, height: 520)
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
