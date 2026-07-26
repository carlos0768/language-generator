import SwiftUI

struct SidebarView: View {
    @EnvironmentObject private var store: SimulationStore

    var body: some View {
        List(selection: $store.selectedSection) {
            ForEach(SidebarSection.allCases) { section in
                Label(section.rawValue, systemImage: section.systemImage)
                    .tag(section)
            }
        }
        .listStyle(.sidebar)
    }
}
