import LangBridge
import SwiftUI

/// Family tree of descendant languages (PRD 25). Selecting a node switches
/// every other view to that language; languages alive at the scrubber
/// position are highlighted.
struct FamilyTreeView: View {
    @EnvironmentObject private var store: SimulationStore

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 0) {
                if let root = store.bridge.familyTree() {
                    TreeNodeView(node: root, depth: 0)
                } else {
                    Text("系統樹がありません").foregroundStyle(.secondary)
                }
            }
            .padding()
            .frame(maxWidth: .infinity, alignment: .leading)
        }
    }
}

private struct TreeNodeView: View {
    @EnvironmentObject private var store: SimulationStore
    let node: LETreeNode
    let depth: Int

    private var isAlive: Bool {
        node.birthGen <= store.generation &&
            (node.children.isEmpty
                ? store.generation <= node.endGen
                : store.generation < node.endGen)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            Button {
                store.selectedLanguage = node.languageId
            } label: {
                HStack(spacing: 8) {
                    if depth > 0 {
                        Text(String(repeating: "    ", count: depth - 1) + "└─")
                            .font(.system(.body, design: .monospaced))
                            .foregroundStyle(.secondary)
                    }
                    Circle()
                        .fill(isAlive ? Color.green : Color.gray.opacity(0.4))
                        .frame(width: 8, height: 8)
                    Text(node.name)
                        .fontWeight(store.selectedLanguage == node.languageId
                                    ? .bold : .regular)
                    Text("世代 \(node.birthGen)–\(node.endGen)")
                        .font(.callout)
                        .foregroundStyle(.secondary)
                }
                .padding(.vertical, 4)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)

            ForEach(Array(node.children.enumerated()), id: \.offset) { _, child in
                TreeNodeView(node: child, depth: depth + 1)
            }
        }
    }
}
