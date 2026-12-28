import UIKit

private let disclosureStates = SceneState.expanded | SceneState.collapsed

/// VoiceOver says whether the content that an element opens is shown.
@MainActor func syncExpanded(_ element: NSObject, _ state: UInt32) {
  guard #available(iOS 18.0, *) else { return }
  let status: UIAccessibility.ExpandedStatus =
    state & disclosureStates == 0
    ? .unsupported : state & SceneState.expanded != 0 ? .expanded : .collapsed
  if element.accessibilityExpandedStatus != status { element.accessibilityExpandedStatus = status }
}

/// The cell of a disclosure is its summary, which fills the row. The line under the row starts
/// where the cell's content does.
@MainActor func groupedCell(_ snapshot: Snapshot, _ row: ExactSceneNode) -> ExactSceneNode {
  guard let first = snapshot.children(row.node).first, let cell = snapshot.node(first),
    cell.frame.width == row.frame.width,
    let authored: ExactSceneAuthored = snapshot.row(first, .authored),
    authored.state & disclosureStates != 0
  else { return row }
  return cell
}
