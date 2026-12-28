import UIKit

// Resolve names when the mounted tree changes. A scroll callback visits only
// the consumers of that scroller, including siblings reached through a scope.
@MainActor final class ScrollTimelines: NSObject {
  private struct Binding {
    let timeline: MotionTimeline
    let specs: [MotionAnimSpec]
  }

  private var rows: [UInt32: Binding] = [:]
  private var targets: [UInt32: [(node: UInt32, view: ViewTimeline?)]] = [:]
  private weak var session: SessionView?
  private let delegated = NSHashTable<UIScrollView>.weakObjects()

  func update(_ id: UInt32, _ timeline: MotionTimeline?, _ enter: [MotionAnimSpec]) -> Bool {
    rows[id] = timeline.map { Binding(timeline: $0, specs: enter) }
    return (timeline?.consumer ?? 0) != 0
  }

  func drives(_ id: UInt32) -> Bool { (rows[id]?.timeline.consumer ?? 0) != 0 }

  func remove(_ id: UInt32) {
    rows.removeValue(forKey: id)
    targets.removeValue(forKey: id)
  }

  func detach() {
    NotificationCenter.default.removeObserver(self)
    rows.removeAll()
    targets.removeAll()
    releaseDelegates()
    session = nil
  }

  private func releaseDelegates() {
    for scroll in delegated.allObjects {
      let id = UInt32(clamping: scroll.tag)
      if targets[id] != nil && session?.views[id] === scroll { continue }
      if scroll.delegate === session && !endRevealActive(scroll) { scroll.delegate = nil }
      delegated.remove(scroll)
    }
  }

  @objc private func preferenceChanged(_ note: Notification) {
    session?.refreshMotionAppearance()
  }

  func sync(_ host: MotionHost, _ session: SessionView) {
    guard !rows.isEmpty else {
      if self.session != nil { detach() }
      return
    }
    guard let snapshot = session.snapshot else { return }
    if self.session == nil {
      self.session = session
      NotificationCenter.default.addObserver(
        self, selector: #selector(preferenceChanged(_:)),
        name: UIAccessibility.reduceMotionStatusDidChangeNotification, object: nil)
    }
    func scopes(_ id: UInt32, _ name: UInt32) -> Bool {
      guard let scope = rows[id]?.timeline.scope else { return false }
      return scope.first == 0 || scope.contains(name)
    }
    // A name exported by two descendants is inactive. A nested scope
    // shields its own sources from an outer scope with the same name.
    var exported: [UInt32: [UInt32: [UInt32]]] = [:]
    targets.removeAll(keepingCapacity: true)
    for (id, row) in rows where row.timeline.source != 0 {
      let name = row.timeline.source
      var parent = snapshot.parent(id)
      while let node = UInt32(exactly: parent) {
        if scopes(node, name) {
          exported[node, default: [:]][name, default: []].append(id)
          break
        }
        parent = snapshot.parent(node)
      }
    }
    func resolve(_ id: UInt32, _ name: UInt32) -> UInt32? {
      var cursor = Int64(id)
      while let node = UInt32(exactly: cursor) {
        if rows[node]?.timeline.source == name { return node }
        if scopes(node, name) {
          guard let ids = exported[node]?[name], ids.count == 1 else { return nil }
          return ids[0]
        }
        cursor = snapshot.parent(node)
      }
      return nil
    }
    withoutMotionActions {
      for (id, row) in rows where row.timeline.consumer != 0 {
        let view = ViewTimeline(row.timeline.consumer, id, session, snapshot)
        guard let source = view?.source ?? resolve(id, row.timeline.consumer) else {
          host.seek(id, specs: row.specs, progress: nil, on: session)
          continue
        }
        if rows[source]?.timeline.drag == true {
          targets[source, default: []].append((id, view))
          continue
        }
        guard let scroll = session.views[source] as? UIScrollView else {
          host.seek(id, specs: row.specs, progress: nil, on: session)
          continue
        }
        if scroll.delegate == nil {
          scroll.delegate = session
          delegated.add(scroll)
        }
        targets[source, default: []].append((id, view))
      }
      releaseDelegates()
      for id in targets.keys {
        if rows[id]?.timeline.drag == true {
          let offset =
            gestureMotionPose(session, id)?.transform.offset
            ?? gestureMotionTarget(session, id)?.offset ?? .zero
          follow(id, offset, host, session)
        } else if let scroll = session.views[id] as? UIScrollView {
          seek(id, scroll, host, session)
        }
      }
    }
  }

  /// `offset` is the translation on screen, during the drag and as the release settles.
  func follow(_ id: UInt32, _ offset: CGPoint, _ host: MotionHost, _ session: SessionView) {
    guard let source = rows[id]?.timeline, source.drag, let consumers = targets[id] else { return }
    let at = Double(source.horizontal ? offset.x : offset.y)
    for (node, _) in consumers {
      guard let row = rows[node] else { continue }
      let t = row.timeline
      let (a, b) = (Double(t.start), Double(t.end))
      // A range that descends runs forwards as the drag moves left or up.
      let progress = a == b ? (at < a ? -1 : 1) : (at - a) / (b - a)
      // A drag has no length to take a percentage of.
      host.seek(
        node, specs: row.specs, progress: t.percentMask == 0 ? progress : nil, byFinger: true,
        on: session)
    }
  }

  func seek(_ id: UInt32, _ scroll: UIScrollView, _ host: MotionHost, _ session: SessionView) {
    guard session.views[id] === scroll, let consumers = targets[id] else { return }
    let visible = scroll.bounds.inset(by: scroll.adjustedContentInset)
    let content = scroll.contentSize
    let offset: CGFloat
    let extent: CGFloat
    if rows[id]?.timeline.horizontal == true {
      extent = content.width - visible.width
      offset = scrollsLeft(session, id) ? extent - visible.minX : visible.minX
    } else {
      extent = content.height - visible.height
      offset = visible.minY
    }
    let named = (min(max(0, Double(offset)), Double(extent)), Double(extent))
    for (node, view) in consumers {
      let (at, extent) = view?.travel(visible, content) ?? named
      guard let row = rows[node] else { continue }
      let t = row.timeline
      let a = Double(t.start) * (t.percentMask & 1 == 0 ? 1 : extent / 100)
      let b = Double(t.end) * (t.percentMask & 2 == 0 ? 1 : extent / 100)
      let progress = b > a ? (at - a) / (b - a) : (at < a ? -1.0 : 1.0)
      host.seek(node, specs: row.specs, progress: extent > 0 ? progress : nil, on: session)
    }
  }
}

private func endRevealActive(_: some UIScrollView) -> Bool { false }

@MainActor func scrollTimelineMotionHook(
  _ session: SessionView, _ id: UInt32, _ scroll: UIScrollView
) {
  guard let host = MotionHost.attached(to: session) else { return }
  withoutMotionActions { host.timelines.seek(id, scroll, host, session) }
}
