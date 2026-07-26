import LangBridge
import SwiftUI

/// Sound-change rules active in the selected language's history, with their
/// categories, time ranges and diffusion profiles (PRD 9/10).
struct RulesView: View {
    @EnvironmentObject private var store: SimulationStore

    private struct RuleModel: Identifiable {
        let id: Int
        let rule: LERuleInfo
    }

    private var rules: [RuleModel] {
        store.bridge.rules(language: store.selectedLanguage)
            .enumerated()
            .map { RuleModel(id: $0.offset, rule: $0.element) }
    }

    var body: some View {
        List(rules) { model in
            VStack(alignment: .leading, spacing: 4) {
                HStack {
                    Text(model.rule.category.capitalized)
                        .font(.caption)
                        .padding(.vertical, 2)
                        .padding(.horizontal, 6)
                        .background(Capsule().fill(Color.accentColor.opacity(0.15)))
                    Spacer()
                    Text("gen \(model.rule.startGen)–\(model.rule.endGen)")
                        .foregroundStyle(.secondary)
                        .font(.callout)
                }
                Text(model.rule.text)
                    .fixedSize(horizontal: false, vertical: true)
                Text(String(
                    format: "diffusion: starts at %.0f%%, spread rate %.2f, ceiling %.0f%%",
                    model.rule.initialAdoption * 100,
                    model.rule.spreadRate,
                    model.rule.maxAdoption * 100))
                    .font(.caption)
                    .foregroundStyle(.secondary)
            }
            .padding(.vertical, 4)
        }
    }
}
