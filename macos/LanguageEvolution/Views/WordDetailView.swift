import LangBridge
import SwiftUI

/// Complete derivation history of one word (PRD 22): every intermediate form
/// with the rule that produced it and the generation it happened.
struct WordDetailView: View {
    @EnvironmentObject private var store: SimulationStore
    let meaning: UInt32

    private struct StepModel: Identifiable {
        let id: Int
        let generation: UInt32
        let form: String
        let ruleText: String
    }

    private var steps: [StepModel] {
        store.bridge.derivation(meaning: meaning,
                                language: store.selectedLanguage)
            .enumerated()
            .map { index, step in
                StepModel(id: index, generation: step.generation,
                          form: step.form, ruleText: step.ruleText)
            }
    }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 6) {
                ForEach(steps) { step in
                    if !step.ruleText.isEmpty {
                        HStack(alignment: .top, spacing: 6) {
                            Image(systemName: "arrow.down")
                                .foregroundStyle(.tint)
                            Text(step.ruleText)
                                .foregroundStyle(.secondary)
                                .font(.callout)
                        }
                        .padding(.leading, 90)
                    }
                    HStack(spacing: 12) {
                        Text("gen \(step.generation)")
                            .foregroundStyle(.secondary)
                            .font(.system(.callout, design: .monospaced))
                            .frame(width: 78, alignment: .trailing)
                        Text(step.form)
                            .font(.system(.title3, design: .monospaced))
                            .bold(step.generation <= store.generation)
                            .foregroundStyle(
                                step.generation <= store.generation
                                    ? .primary : .secondary)
                    }
                }
            }
            .padding()
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .background(Color(nsColor: .underPageBackgroundColor))
    }
}
