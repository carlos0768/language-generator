import AppKit
import SwiftUI

/// Running as a bare SwiftPM executable (no .app bundle / Info.plist), the
/// process is not treated as a regular foreground application, so SwiftUI
/// windows never appear. Promote it explicitly and bring it to the front.
final class AppActivator: NSObject, NSApplicationDelegate {
    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(.regular)
        NSApp.activate(ignoringOtherApps: true)
    }

    func applicationShouldTerminateAfterLastWindowClosed(
        _ sender: NSApplication
    ) -> Bool {
        true
    }
}

@main
struct LanguageEvolutionApp: App {
    @NSApplicationDelegateAdaptor(AppActivator.self) private var activator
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
