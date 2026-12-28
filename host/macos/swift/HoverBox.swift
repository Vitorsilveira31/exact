import AppKit

/// The numbers of a `HoverEvent`: the box of an element from the viewport, and no pen. An inline
/// element has a box in each line.
@MainActor func hoverBox(
  _ host: SessionView, _ id: UInt32, _ run: MacHoverRun?, _ snapshot: Snapshot
) -> String {
  var box = run?.box(id, snapshot)
  // A layout group has a place in the scene and no view.
  var (at, place) = (id, NSRect?.none)
  while box == nil, let node = snapshot.node(at) {
    let shown = place ?? NSRect(x: 0, y: 0, width: Double(node.width), height: Double(node.height))
    if let view = host.views[at] {
      box = view.convert(shown, to: nil)
    } else {
      place = shown.offsetBy(dx: Double(node.x), dy: Double(node.y))
      guard let parent = UInt32(exactly: snapshot.parent(at)) else { break }
      at = parent
    }
  }
  guard let box else { return "" }
  let shown = host.pointerRoot.convert(box, from: nil)
  return "\(shown.minX),\(shown.minY),\(shown.width),\(shown.height),0"
}
