import UIKit

// A swipe's actions can be as wide as its content. Follow the cell marked by the sheet,
// including a summary or a cell nested in an authored wrapper.
private func swipeCell(_ scene: Snapshot, _ id: UInt32) -> ExactSceneNode? {
  for child in scene.children(id) {
    guard let node = scene.node(child), !node.frame.isEmpty, node.kind != SceneKind.image.rawValue
    else { continue }
    if let site: ExactSceneSite = scene.row(child, .site), site.grouped_edges & 8 != 0 {
      return node
    }
    if let cell = swipeCell(scene, child) { return cell }
  }
  return nil
}

@MainActor private func pane(_ host: SessionView, _ scene: Snapshot, _ card: UInt32)
  -> (id: UInt32, list: UIScrollView, frame: CGRect, width: CGFloat)?
{
  guard var frame = scene.node(card)?.frame else { return nil }
  var next = card
  while let id = UInt32(exactly: scene.parent(next)), let node = scene.node(id) {
    if let list = host.views[id] as? UIScrollView { return (id, list, frame, node.frame.width) }
    frame.origin.x += node.frame.minX
    next = id
  }
  return nil
}

@MainActor func readableLine(
  _ host: SessionView, _ scene: Snapshot, _ card: UInt32, _ row: ExactSceneNode, _ rtl: Bool
) -> (ExactSceneNode, CGFloat) {
  let cell = row.flags & SceneFlag.scrolls != 0 ? swipeCell(scene, row.node) ?? row : row
  guard let p = pane(host, scene, card) else { return (cell, groupedSeparatorEnd) }
  let guide = readableGuideInsets(p.list)
  let taken =
    rtl ? CGFloat(guide.left) - p.frame.minX : p.frame.maxX - p.width + CGFloat(guide.right)
  return (cell, max(groupedSeparatorEnd, taken))
}

// A change at the trailing edge need not move any text or produce a scene revision.
@MainActor func refreshReadableLines(_ host: SessionView, _ id: UInt32) {
  guard let scene = host.snapshot else { return }
  let lines = host.groupedLines
  let cards = lines.shapes.keys.filter { pane(host, scene, $0)?.id == id }
  lines.draw(host, scene, Set(cards))
}
