import AppKit

/// Moves what stands around a box while its height is on the way, as a layout of each frame would.
@MainActor struct MacHeights {
  private struct Place {
    let id: UInt32
    let view: NSView
    let top, height: CGFloat
    weak var parent: NSView?
  }
  private static let top = "exact.layout.position.y"
  private static let height = "exact.layout.bounds.size.height"
  private var places: [ObjectIdentifier: Place] = [:]

  /// The top of the layout box, without the transform that its row adds.
  private static func top(_ view: NSView, _ row: ExactSceneTransform?) -> CGFloat {
    (view.layer?.position.y ?? 0) - (row?.offset(view.bounds.size).y ?? 0)
  }

  mutating func placing(_ id: UInt32, _ view: NSView, _ row: ExactSceneTransform?) {
    // A layout transition has a clock of its own.
    guard (row?.transitions ?? 0) & 16 == 0 else { return }
    places[ObjectIdentifier(view)] = Place(
      id: id, view: view, top: Self.top(view, row), height: view.bounds.height,
      parent: view.superview)
  }

  /// Siblings of `box` take its clock, and so do its ancestors up to the first that keeps its size.
  mutating func follow(
    _ box: NSView, _ timing: ExactSceneTransitionTiming, _ now: CFTimeInterval,
    _ host: SessionView, _ snapshot: Snapshot
  ) {
    var ring = box.superview
    while let parent = ring {
      let known = places[ObjectIdentifier(parent)] != nil
      for (key, place) in places where place.view.superview === parent {
        places[key] = nil
        let row: ExactSceneTransform? = snapshot.row(place.id, .transform)
        let grows = place.height - place.view.bounds.height
        guard place.parent === parent, let layer = place.view.layer,
          grows == 0 || row?.boxTiming == nil
        else { continue }
        let moves = place.top - Self.top(place.view, row)
        // A drawn picture would stretch with its layer.
        for (key, change) in [(Self.top, moves), (Self.height, layer.contents == nil ? grows : 0)]
        where change != 0 {
          let last = layer.animation(forKey: key) as? CABasicAnimation
          let from = change + (last.map { MacPose.left($0, at: now) } ?? 0)
          let path = String(key.dropFirst("exact.layout.".count))
          let clock = timing.animation(path, from: from, to: CGFloat(0), now: now)
          if timing.duration == 0 { clock.beginTime = now }
          clock.isAdditive = true
          layer.add(clock, forKey: key)
        }
        mirror(place.view, host)
      }
      guard known else { return }
      ring = parent.superview
    }
  }

  /// A view that is reused or put to rest keeps no clock on the layer that paints it.
  static func drop(_ view: NSView) {
    let fill = (view as? SceneBoxView)?.fillLayer
    for key in [top, height] { fill?.removeAnimation(forKey: key) }
  }

  /// An outer shadow stands beside its box, and a rounded box paints on a layer inside its own.
  func mirror(_ view: NSView, _ host: SessionView) {
    guard let box = view as? SceneBoxView, let layer = box.layer else { return }
    let move = layer.animation(forKey: Self.top) as? CABasicAnimation
    let grow = layer.animation(forKey: Self.height) as? CABasicAnimation
    let end = grow?.isAdditive == false ? layer.bounds.height : 0
    func copy(
      _ clock: CABasicAnimation?, _ key: String, to other: CALayer, minus end: CGFloat = 0,
      times share: CGFloat = 1
    ) {
      guard let copy = clock?.copy() as? CABasicAnimation, let from = copy.fromValue as? CGFloat,
        let to = copy.toValue as? CGFloat
      else { return other.removeAnimation(forKey: key) }
      copy.keyPath = String(key.dropFirst("exact.layout.".count))
      (copy.fromValue, copy.toValue) = ((from - end) * share, (to - end) * share)
      copy.isAdditive = true
      other.add(copy, forKey: key)
    }
    // The box draws at its scale, and the frame of its shadow has that size.
    let pose = layer.affineTransform()
    for shadow in appOuterShadowCarriers(host, box.nodeId).compactMap(\.layer) {
      copy(move, Self.top, to: shadow)
      copy(grow, Self.height, to: shadow, minus: end, times: hypot(pose.c, pose.d))
    }
    if let fill = box.fillLayer, !(fill is CAShapeLayer) {
      copy(grow, Self.top, to: fill, minus: end, times: fill.anchorPoint.y)
      copy(grow, Self.height, to: fill, minus: end)
    }
  }
}
