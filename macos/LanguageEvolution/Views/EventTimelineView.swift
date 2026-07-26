import LangBridge
import SwiftUI

/// Chronological list of evolution events up to the scrubber position
/// (PRD 19/28), with causal links expanded.
struct EventTimelineView: View {
    @EnvironmentObject private var store: SimulationStore
    @State private var typeFilter: String = "All"

    private static let knownTypes = [
        "All", "SoundChange", "WordReplacement", "CaseLoss", "CaseCreation",
        "WordOrderShift", "Grammaticalization", "PhonemeCreation",
        "PhonemeLoss", "LanguageSplit",
    ]

    private struct EventModel: Identifiable {
        let id: UInt32
        let event: LEEvent
    }

    private var events: [EventModel] {
        store.bridge.events(language: store.selectedLanguage,
                            upTo: store.generation)
            .filter { typeFilter == "All" || $0.typeName == typeFilter }
            .map { EventModel(id: $0.eventId, event: $0) }
    }

    var body: some View {
        VStack(spacing: 0) {
            HStack {
                Picker("種類", selection: $typeFilter) {
                    ForEach(Self.knownTypes, id: \.self) { key in
                        Text(key == "All" ? "すべて" : L10n.eventType(key))
                            .tag(key)
                    }
                }
                .frame(maxWidth: 280)
                Spacer()
                Text("\(events.count)件のイベント")
                    .foregroundStyle(.secondary)
            }
            .padding()

            List(events) { model in
                VStack(alignment: .leading, spacing: 3) {
                    HStack {
                        Text(L10n.eventType(model.event.typeName))
                            .font(.caption)
                            .padding(.vertical, 2)
                            .padding(.horizontal, 6)
                            .background(Capsule().fill(color(for: model.event.typeName).opacity(0.2)))
                        Text("世代 \(model.event.generation)")
                            .font(.callout)
                            .foregroundStyle(.secondary)
                        Text(store.bridge.languageName(model.event.languageId))
                            .font(.callout)
                            .foregroundStyle(.secondary)
                    }
                    Text(model.event.text)
                        .fixedSize(horizontal: false, vertical: true)
                    ForEach(model.event.causes, id: \.self) { cause in
                        Label(cause, systemImage: "arrow.turn.down.right")
                            .font(.callout)
                            .foregroundStyle(.secondary)
                    }
                }
                .padding(.vertical, 3)
            }
        }
    }

    private func color(for type: String) -> Color {
        switch type {
        case "SoundChange": return .blue
        case "CaseLoss", "WordOrderShift": return .orange
        case "Grammaticalization": return .purple
        case "PhonemeCreation": return .green
        case "PhonemeLoss": return .red
        case "LanguageSplit": return .teal
        default: return .gray
        }
    }
}
