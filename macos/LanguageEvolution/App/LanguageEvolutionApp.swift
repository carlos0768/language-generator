import SwiftUI

@main
struct LanguageEvolutionApp: App {
    @StateObject private var store = SimulationStore()

    var body: some Scene {
        WindowGroup("Language Evolution Simulator") {
            ContentView()
                .environmentObject(store)
                .frame(minWidth: 980, minHeight: 640)
        }
        .commands {
            CommandGroup(after: .newItem) {
                Button("Run Simulation…") { store.showConfig = true }
                    .keyboardShortcut("r", modifiers: [.command])
                Divider()
                Button("Open Project…") { store.openProject() }
                    .keyboardShortcut("o", modifiers: [.command])
                Button("Save Project…") { store.saveProject() }
                    .keyboardShortcut("s", modifiers: [.command])
                    .disabled(!store.hasResult)
            }
        }
    }
}
