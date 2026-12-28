// A scroll view whose content continues to the left starts at its right end. UIKit counts from the
// left edge, so a change of the travel would move the content under the reader. Keep the distance
// from the right end instead.
@MainActor struct LeftwardScrolls {
  private struct Place {
    let x, left, right: CGFloat
    let leftward: Bool
  }
  // Nil for a scroll view that this revision mounts.
  private var before: [UInt32: Place?] = [:]

  init(_ host: SessionView, _ snapshot: Snapshot, _ revision: Revision, _ replaced: [UInt32]) {
    // Content that shrinks to its scroll view takes the extent away.
    let fitting = revision.removals.lazy
      .filter { $0.table == SceneTable.scrollextent.rawValue }
      .map { UInt32(truncatingIfNeeded: $0.key) }
    for id in revision.nodes.map(\.node) + revision.scroll_extents.map(\.node) + fitting {
      guard let scroll = host.views[id] as? UIScrollView else {
        before.updateValue(nil, forKey: id)
        continue
      }
      before.updateValue(Self.place(scroll, snapshot.node(id)), forKey: id)
    }
    for id in replaced where before.keys.contains(id) { before.updateValue(nil, forKey: id) }
  }

  private static func place(_ scroll: UIScrollView, _ node: ExactSceneNode?) -> Place {
    let inset = scroll.adjustedContentInset
    let right = scroll.contentSize.width + inset.right - scroll.bounds.width
    return Place(
      x: scroll.contentOffset.x, left: -inset.left, right: max(-inset.left, right),
      leftward: (node?.flags ?? 0) & SceneFlag.layoutRtl != 0)
  }

  /// These views show another visit, which starts at its own start.
  mutating func restart(_ renewed: [UInt32]) {
    for id in renewed { before.updateValue(nil, forKey: id) }
  }

  func restore(_ host: SessionView, _ snapshot: Snapshot, moved: (UInt32, UIScrollView) -> Void) {
    for (id, old) in before {
      guard let scroll = host.views[id] as? UIScrollView, !(scroll is UITextView) else { continue }
      let now = Self.place(scroll, snapshot.node(id))
      guard now.leftward || old?.leftward == true else { continue }
      var x = now.right
      if let old {
        let distance = old.leftward ? old.right - old.x : old.x - old.left
        x = now.leftward ? now.right - distance : now.left + distance
        // Leave an elastic edge to the finger that pulls it.
        if old.x >= old.left && old.x <= old.right { x = max(now.left, min(now.right, x)) }
      }
      guard x != now.x else { continue }
      joinLayout(host) { scroll.contentOffset.x = x }
      moved(id, scroll)
    }
  }
}

private func joinLayout(_: some UIView, _ change: () -> Void) { change() }

@MainActor func scrollsLeft(_ host: SessionView, _ id: UInt32) -> Bool {
  (host.snapshot?.node(id)?.flags ?? 0) & SceneFlag.layoutRtl != 0
}
