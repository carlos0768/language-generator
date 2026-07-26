import AppKit
import LangBridge
import SwiftUI
import UniformTypeIdentifiers

/// Sidebar sections (PRD 20).
enum SidebarSection: String, CaseIterable, Identifiable {
    case vocabulary = "Vocabulary"
    case grammar = "Grammar"
    case phonology = "Phonology"
    case rules = "Rules"
    case familyTree = "Family Tree"
    case comparison = "Comparison"
    case timeline = "Event Timeline"

    var id: String { rawValue }

    var systemImage: String {
        switch self {
        case .vocabulary: return "textformat.abc"
        case .grammar: return "list.bullet.indent"
        case .phonology: return "waveform"
        case .rules: return "function"
        case .familyTree: return "point.3.connected.trianglepath.dotted"
        case .comparison: return "rectangle.split.2x1"
        case .timeline: return "clock"
        }
    }
}

/// Editable simulation parameters bound to the config sheet.
struct ConfigModel {
    var seed: String = "483294"
    var generations: Double = 800
    var soundChangeRate: Double = 1.0
    var grammarChangeRate: Double = 1.0
    var lexicalReplacementRate: Double = 1.0
    var enableBranching: Bool = true
    var branchingRate: Double = 0.004
    var maxLanguages: Double = 3

    func toBridge() -> LEConfig {
        let cfg = LEConfig()
        cfg.seed = UInt64(seed) ?? 483294
        cfg.generations = UInt32(generations)
        cfg.soundChangeRate = soundChangeRate
        cfg.grammarChangeRate = grammarChangeRate
        cfg.lexicalReplacementRate = lexicalReplacementRate
        cfg.enableBranching = enableBranching
        cfg.branchingRate = branchingRate
        cfg.maxLanguages = UInt32(maxLanguages)
        return cfg
    }
}

/// Owns the bridge and all UI-facing state. Scrubbing `currentGeneration`
/// updates every view simultaneously (PRD 26) because they all derive their
/// data from it.
@MainActor
final class SimulationStore: ObservableObject {
    let bridge = LESimulationBridge()

    @Published var hasResult = false
    @Published var currentGeneration: Double = 0
    @Published var selectedSection: SidebarSection = .vocabulary
    @Published var selectedLanguage: UInt32 = 0
    @Published var selectedMeaning: UInt32?
    @Published var searchText = ""
    @Published var showConfig = false
    @Published var config = ConfigModel()
    @Published var comparisonLeft: UInt32 = 0
    @Published var comparisonRight: UInt32 = 0
    @Published var lastError: String?

    var generations: UInt32 { bridge.generations }
    var generation: UInt32 { UInt32(currentGeneration.rounded()) }

    /// Languages alive at the scrubber position; leaves when scrubbed to the
    /// end. Selection is kept valid whenever the scrubber moves.
    var aliveLanguageIds: [UInt32] {
        bridge.languages(at: generation).map { $0.uint32Value }
    }

    var allLanguageIds: [UInt32] {
        bridge.allLanguageIds().map { $0.uint32Value }
    }

    func runSimulation() {
        guard bridge.runDemo(config: config.toBridge()) else {
            lastError = "Simulation failed"
            return
        }
        finishRun()
    }

    private func finishRun() {
        hasResult = bridge.hasResult
        currentGeneration = Double(bridge.generations)
        let alive = aliveLanguageIds
        selectedLanguage = alive.first ?? 0
        comparisonLeft = alive.first ?? 0
        comparisonRight = alive.count > 1 ? alive[1] : (alive.first ?? 0)
        selectedMeaning = nil
    }

    /// Clamp the language selection when scrubbing makes it invalid (e.g.
    /// scrubbing before the selected language's birth).
    func ensureValidSelection() {
        let alive = aliveLanguageIds
        if !alive.isEmpty && !alive.contains(selectedLanguage) {
            selectedLanguage = alive.first!
        }
    }

    // MARK: - Project I/O

    func openProject() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [UTType.json]
        panel.allowsMultipleSelection = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        do {
            let json = try String(contentsOf: url, encoding: .utf8)
            if bridge.loadProject(json: json) {
                finishRun()
            } else {
                lastError = "Not a valid project file"
            }
        } catch {
            lastError = error.localizedDescription
        }
    }

    func saveProject() {
        guard let json = bridge.saveProjectJSON() else { return }
        let panel = NSSavePanel()
        panel.allowedContentTypes = [UTType.json]
        panel.nameFieldStringValue = "MyLanguage.json"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        do {
            try json.write(to: url, atomically: true, encoding: .utf8)
        } catch {
            lastError = error.localizedDescription
        }
    }
}
