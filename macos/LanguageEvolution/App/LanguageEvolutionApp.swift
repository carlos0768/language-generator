import AppKit
import SwiftUI

/// Running as a bare SwiftPM executable (no .app bundle / Info.plist), the
/// process is not treated as a regular foreground application, so SwiftUI
/// windows never appear. Promote it explicitly and bring it to the front.
/// (For a proper bundle, use scripts/make_app.sh instead.)
final class AppActivator: NSObject, NSApplicationDelegate {
    func applicationWillFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(.regular)
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.activate(ignoringOtherApps: true)
        // When unbundled, SwiftUI may create the window a beat after launch;
        // re-activate once the run loop settles so it reliably comes forward.
        DispatchQueue.main.async {
            NSApp.setActivationPolicy(.regular)
            NSApp.activate(ignoringOtherApps: true)
            NSApp.windows.first?.makeKeyAndOrderFront(nil)
        }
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
