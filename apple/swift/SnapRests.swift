import CoreGraphics

/// A scroller that rests at a stop stays there when its size or content changes (CSS Scroll
/// Snap 1, section 6.3).
@MainActor struct SnapRests {
  private var areas: [UInt32: (generation: UInt32?, x: Int?, y: Int?)] = [:]

  /// Reads the scrollers before `revision` applies.
  init(_ host: SessionView, _ snapshot: Snapshot, _ revision: Revision) {
    guard revision.header.whole == 0, !snapshot.snapAreas.owner.isEmpty else { return }
    func capture(_ id: UInt32) {
      guard areas[id] == nil, let port: ExactSceneSnapPort = snapshot.row(id, .snapport),
        let rest = snapRest(host, snapshot, id)
      else { return }
      func area(_ vertical: Bool) -> Int? {
        snapshot.snapAreas.resting(
          id, port, vertical, at: rest.at, range: rest.range, visible: rest.visible)
      }
      areas[id] = (
        snapshot.node(id)?.generation, area(false), rest.placesRows ? nil : area(true)
      )
    }
    for row in revision.nodes { capture(row.node) }
    for row in revision.snapports { capture(row.node) }
    // An unchanged stop at the end can come within reach as the document grows.
    for row in revision.scroll_extents { capture(row.node) }
    for row in revision.snapareas { capture(row.owner) }
    for removal in revision.removals
    where removal.table == SceneTable.snaparea.rawValue || removal.table == SceneTable.node.rawValue
    {
      if let id = snapshot.snapAreas.owner[UInt32(truncatingIfNeeded: removal.key)] { capture(id) }
    }
  }

  /// These views show another visit, which starts at its own start.
  mutating func restart(_ renewed: [UInt32]) {
    for id in renewed { areas[id] = nil }
  }

  func restore(_ host: SessionView, _ snapshot: Snapshot) {
    for (id, area) in areas {
      guard area.generation == snapshot.node(id)?.generation,
        let port: ExactSceneSnapPort = snapshot.row(id, .snapport),
        let rest = snapRest(host, snapshot, id)
      else { continue }
      func place(_ vertical: Bool, _ node: Int?) -> CGFloat {
        guard let node else { return vertical ? rest.at.y : rest.at.x }
        return snapshot.snapAreas.offset(
          id, port, vertical, resting: node, near: rest.at, range: rest.range,
          visible: rest.visible)
      }
      let offset = CGPoint(x: place(false, area.x), y: place(true, area.y))
      // A host rounds an offset to pixels.
      if max(abs(offset.x - rest.at.x), abs(offset.y - rest.at.y)) > 0.5 {
        moveSnap(host, id, to: offset)
      }
    }
  }
}
