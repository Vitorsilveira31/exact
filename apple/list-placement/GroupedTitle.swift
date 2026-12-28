import CoreGraphics

/// The title that the compiler marked as the start of a grouped row's separator, with its edges in
/// the row's cell. A swipe's content and a disclosure's summary are as wide as the row and are the
/// cell. A title can also stand in a box beside its value.
@MainActor func groupedTitle(_ snapshot: Snapshot, _ id: UInt32, width: CGFloat)
  -> (node: ExactSceneNode, minX: CGFloat, maxX: CGFloat)?
{
  var nested: (node: ExactSceneNode, minX: CGFloat, maxX: CGFloat)?
  for child in snapshot.children(id) {
    guard let node = snapshot.node(child), !node.frame.isEmpty else { continue }
    let frame = node.frame
    if let site: ExactSceneSite = snapshot.row(child, .site), site.grouped_edges >> 31 != 0 {
      // A value beside a symbol-led title can wrap below the entire label.
      // Both are marked. Follow the leading edge of their combined frames.
      if let nested {
        return (nested.node, min(nested.minX, frame.minX), max(nested.maxX, frame.maxX))
      }
      return (node, frame.minX, frame.maxX)
    }
    if nested != nil { break }
    // An unmarked text comes first, so the line starts where the host puts it.
    if node.kind == SceneKind.text.rawValue { return nil }
    guard let title = groupedTitle(snapshot, child, width: frame.width) else { continue }
    let inset = frame.width == width ? 0 : frame.minX
    nested = (title.node, title.minX + inset, title.maxX + inset)
  }
  return nested
}
