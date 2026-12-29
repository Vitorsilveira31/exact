// AppKit may coalesce several scene commits before updateLayer.
// Set the policy here and observe only the fill it actually paints.
@MainActor struct MacBackground {
  private(set) var transition: BackgroundTransition?
  private var generation: UInt32?

  mutating func configure(_ snapshot: Snapshot, _ node: ExactSceneNode, still: Bool) {
    guard let row: ExactSceneTransform = snapshot.row(node.node, .transform),
      row.transitions & 64 != 0
    else {
      reset()
      return
    }
    if generation != node.generation {
      reset()
      generation = node.generation
      transition = BackgroundTransition()
    }
    var timing = row.background_timing
    if still {
      timing.duration = 0
      timing.delay = 0
    }
    transition?.configure(timing)
  }

  mutating func reset() {
    transition?.cancel()
    transition = nil
    generation = nil
  }

  func detach() { transition?.detach() }
  var active: Bool { transition != nil }

  func painted(_ layer: CALayer) {
    guard let transition else { return }
    transition.painted(layer, reduced: NSWorkspace.shared.accessibilityDisplayShouldReduceMotion) {
      watchMotionFill(transition, $0)
    }
  }
}

/// Keep the old model only through the current commit. AppKit owns the
/// destination and Core Animation owns any intermediate value.
@MainActor struct MacTransitions {
  private struct Before {
    let view: NSView
    let generation: UInt32
    let row: ExactSceneTransform
    let opacity: CGFloat
    let shown: CGRect
    let size: CGSize
    let position: CGPoint
    let parent: NSView?
    var wrapperShift = CGPoint.zero
    /// The content of the list around a row that trades places, and where it stood.
    var content: (view: NSView, origin: CGPoint)?
    let correction: CGPoint
    let keyframe: MacScaleSample
  }
  private let viewportChanged: Bool
  private var introduced = Set<UInt32>()
  private var prior: [UInt32: Before] = [:]
  private var around = MacHeights()

  init(_ host: SessionView, _ snapshot: Snapshot, _ revision: Revision) {
    viewportChanged = host.layoutViewport.changed(host)
    if revision.header.whole != 0 {
      guard snapshot.hasTable(.transform) else { return }
      for id in host.views.keys { capture(host, snapshot, id) }
    } else {
      let hasTransform = snapshot.hasTable(.transform)
      for row in revision.transforms {
        if hasTransform { capture(host, snapshot, row.node) }
        // A new transform can arrive on an already attached recycled row.
        if MacLayoutViewport.enabled, row.boxTiming != nil, prior[row.node] == nil {
          introduced.insert(row.node)
        }
      }
      guard hasTransform else { return }
      for row in revision.effects { capture(host, snapshot, row.node) }
      if MacLayoutViewport.enabled { captureRows(host, snapshot, revision) }
      for removal in revision.removals
      where removal.table == SceneTable.transform.rawValue
        || removal.table == SceneTable.effect.rawValue
      {
        capture(host, snapshot, UInt32(truncatingIfNeeded: removal.key))
      }
    }
  }

  private mutating func captureRows(_ host: SessionView, _ snapshot: Snapshot, _ revision: Revision)
  {
    var crossed = Set<UInt32>()
    for list in revision.nodes where list.flags & SceneFlag.scrolls != 0 {
      let next = revision.children.dropFirst(Int(list.children_offset)).prefix(
        Int(list.children_count))
      crossed.formUnion(
        crossingRows(snapshot.children(list.node), next) { snapshot.role($0) == .listitem })
    }

    // A layout-only wrapper already contributes its movement to the child's
    // frame. Remove that part on a correction. A mounted wrapper needs the
    // converse adjustment when two rows trade places.
    for row in revision.nodes where row.children_count > 0 {
      let id = row.node
      guard let old = snapshot.node(id), old.generation == row.generation,
        old.x != row.x || old.y != row.y, snapshot.role(id) == .listitem,
        let owner = UInt32(exactly: snapshot.parent(id)), snapshot.role(owner) == .list
      else { continue }
      let mounted = host.views[id] != nil
      guard mounted == crossed.contains(id) else { continue }
      let sign: CGFloat = mounted ? 1 : -1
      for child in snapshot.children(id) {
        capture(host, snapshot, child, layoutOnly: true)
        guard prior[child] != nil else { continue }
        // The child stands on the pixel grid, so its wrapper moved it by whole pixels.
        let (_, _, origin, grid) = host.placement(child, in: snapshot)
        let x = origin.x + CGFloat(row.x - old.x)
        let y = origin.y + CGFloat(row.y - old.y)
        prior[child]?.wrapperShift = CGPoint(
          x: sign * (grid.snap(origin.x) - grid.snap(x)),
          y: sign * (grid.snap(origin.y) - grid.snap(y)))
      }
    }

    // The list can keep the rows on screen in place by moving its content.
    for id in crossed {
      for child in snapshot.children(id) {
        capture(host, snapshot, child, layoutOnly: true)
        guard let content = (host.views[id] ?? host.views[child])?.superview else { continue }
        prior[child]?.content = (content, Self.scrolled(content))
      }
    }
  }

  /// Where the content of a scroll view starts in its visible part.
  private static func scrolled(_ content: NSView) -> CGPoint {
    guard let clip = content.enclosingScrollView?.contentView else { return .zero }
    let start = content.convert(NSPoint.zero, to: clip)
    return CGPoint(x: start.x - clip.bounds.minX, y: start.y - clip.bounds.minY)
  }

  // Placement includes descendants carried by a layout-only parent.
  // The transform row is unchanged unless we handled it before the commit.
  mutating func placing(_ host: SessionView, _ snapshot: Snapshot, _ id: UInt32) {
    guard MacLayoutViewport.enabled, snapshot.hasTable(.transform),
      !introduced.contains(id), host.views[id]?.superview != nil
    else { return }
    capture(host, snapshot, id, layoutOnly: true)
    if let view = host.views[id] {
      around.placing(id, view, prior[id]?.row ?? snapshot.row(id, .transform))
    }
  }

  private mutating func capture(
    _ host: SessionView, _ snapshot: Snapshot, _ id: UInt32, layoutOnly: Bool = false
  ) {
    guard prior[id] == nil, let view = host.views[id],
      let node = snapshot.node(id),
      let row: ExactSceneTransform = snapshot.row(id, .transform), row.transitions != 0
    else { return }
    if layoutOnly && row.boxTiming == nil { return }
    let placed = row.factors
    let sample =
      macScaleKeyframes && row.transitions & 17 != 0
      ? host.fades.scale(id, resting: placed.x) : nil
    var correction = CGPoint.zero
    // A layout spring and a centred scale both add to position. Recover
    // the scale part from its own clock before replacing either animation.
    if row.boxTiming != nil, macScaleKeyframes || row.transitions & 1 != 0,
      let layer = view.layer
    {
      if sample != nil || Self.isScaling(layer),
        let live = layer.presentation()
      {
        let shown = Self.displayedScale(live, sign: sample ?? placed.x)
        correction = row.centre(
          view.bounds.size, at: CGPoint(x: placed.x - shown.x, y: placed.y - shown.y))
      }
    }
    prior[id] = Before(
      view: view, generation: node.generation, row: row, opacity: view.alphaValue,
      shown: Self.shown(view), size: view.bounds.size,
      position: view.layer?.position ?? .zero,
      parent: view.superview, correction: correction, keyframe: MacScaleSample(value: sample))
  }

  // Rotation hides the sign of a scale. Take it from the active track.
  private static func displayedScale(_ layer: CALayer, sign: CGFloat) -> CGPoint {
    let matrix = layer.affineTransform()
    let unit: CGFloat = macScaleKeyframes && sign < 0 ? -1 : 1
    return CGPoint(x: unit * hypot(matrix.a, matrix.b), y: unit * hypot(matrix.c, matrix.d))
  }

  private static let scaleKeys = [
    "exact.transform.scale.x", "exact.transform.scale.y", "exact.position.x", "exact.position.y",
  ]
  private static let layoutKeys: Set<String> = [
    "exact.layout.position.x", "exact.layout.position.y",
    "exact.layout.bounds.size.width", "exact.layout.bounds.size.height",
  ]
  private static let allResetKeys = layoutKeys.union(scaleKeys).union([
    "exact.transform.translation.x", "exact.transform.translation.y", "exact.opacity",
    "exact.label", "exact.label.front", MacPose.key,
  ])

  /// A change of one factor animates only its own axis. A held scale can
  /// leave only the pivot displacement running.
  private static func isScaling(_ layer: CALayer) -> Bool {
    layer.animationKeys()?.contains(where: scaleKeys.contains) == true
  }

  // The old correction is expressed in the old box. Settle both channels
  // together before placing the new bounds. Other property clocks continue.
  static func settleScale(_ view: NSView) {
    guard let layer = view.layer, isScaling(layer) else { return }
    for key in scaleKeys { layer.removeAnimation(forKey: key) }
  }

  /// The area that a scaled or turned view covers in its parent.
  private static func box(_ view: NSView) -> CGRect {
    view.convert(view.bounds, to: view.superview)
  }

  /// A box that is still on its way is where its layer shows it.
  private static func shown(_ view: NSView) -> CGRect {
    let moving = view.layer?.animationKeys()?.contains(where: layoutKeys.contains) == true
    return (moving ? view.layer?.presentation()?.frame : nil) ?? box(view)
  }

  /// Whether a scroll view shows any part of the way from `start` to the box's new place.
  private func showsPlacement(_ view: NSView, from start: CGRect, in snapshot: Snapshot) -> Bool {
    guard let parent = view.superview, let clip = view.enclosingScrollView?.contentView,
      parent.isDescendant(of: clip)
    else { return true }
    // The clip's visible part also accounts for any outer scroller.
    let visible = clip.convert(clip.visibleRect, to: parent)
    var path = start.union(Self.box(view))
    if visible.intersects(path) { return true }
    // A child can stay still on screen only if its own slide cancels its
    // parent's. Include the positions the parent would carry it through.
    var ancestor: NSView? = parent
    while let box = ancestor, box !== clip {
      ancestor = box.superview
      // A box that this change does not place can still be on its way.
      var start = Self.shown(box).origin
      if let id = (box as? SceneLayerNode)?.nodeId, let old = prior[id] {
        guard old.view === box, old.parent === ancestor, old.row.boxTiming != nil,
          snapshot.node(id)?.generation == old.generation,
          let row: ExactSceneTransform = snapshot.row(id, .transform),
          row.transitions == old.row.transitions, let timing = row.boxTiming,
          timing.duration + timing.delay > 0
        else { continue }
        start = old.shown.origin
      }
      let now = Self.box(box).origin
      guard start != now else { continue }
      let before = parent.convert(start, from: ancestor)
      let after = parent.convert(now, from: ancestor)
      path = path.union(path.offsetBy(dx: before.x - after.x, dy: before.y - after.y))
      if visible.intersects(path) { return true }
    }
    return false
  }

  static func clearLayout(_ layer: CALayer?) {
    guard MacLayoutViewport.enabled, let layer, let keys = layer.animationKeys() else { return }
    for key in keys where layoutKeys.contains(key) { layer.removeAnimation(forKey: key) }
  }

  static func recentreTurn(_ view: NSView) { MacPose.recentre(view) }

  static func reset(_ view: NSView) {
    MacHeights.drop(view)
    guard let layer = view.layer, let keys = layer.animationKeys() else { return }
    for key in keys where allResetKeys.contains(key) || isPoseClock(key) {
      layer.removeAnimation(forKey: key)
    }
  }

  func apply(_ host: SessionView, _ snapshot: Snapshot) {
    guard !prior.isEmpty else { return }
    var around = around
    let still = skipsTransitions(host)
    let reduced = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
    let time = CACurrentMediaTime()
    for (id, old) in prior {
      let view = old.view
      // Outer shadows are siblings. Reuse the box's presentation sample and clock.
      func fadeShadows(_ fade: CAAnimation?) {
        for shadow in appOuterShadowCarriers(host, id) {
          if let fade {
            shadow.layer?.add(fade, forKey: "exact.opacity")
          } else {
            shadow.layer?.removeAnimation(forKey: "exact.opacity")
          }
        }
      }
      guard !reduced, host.views[id] === view, let layer = view.layer,
        snapshot.node(id)?.generation == old.generation,
        let row: ExactSceneTransform = snapshot.row(id, .transform),
        row.transitions == old.row.transitions,
        min(row.scale, row.scale_y) > 0, min(old.row.scale, old.row.scale_y) >= 0
      else {
        Self.reset(view)
        if old.row.transitions & 2 != 0 { fadeShadows(nil) }
        continue
      }
      let now = layer.convertTime(time, from: nil)
      let heightKey = "exact.layout.bounds.size.height"
      func update(
        _ key: String, _ from: CGFloat, _ to: CGFloat, _ timing: ExactSceneTransitionTiming,
        relativeTo base: CGFloat? = nil, layout: Bool = false, correction: CGFloat? = nil,
        restart: Bool = false, clocked: Bool = false
      ) {
        let name = (layout ? "exact.layout." : "exact.") + key
        if timing.duration + timing.delay <= 0 || still && (from != to || restart) {
          layer.removeAnimation(forKey: name)
          if key == "opacity" { fadeShadows(nil) }
          return
        }
        guard from != to || restart && layer.animation(forKey: name) != nil else { return }
        var start = from
        let running = layer.animation(forKey: name)
        if clocked {
          start += (running as? CABasicAnimation).map { MacPose.left($0, at: now) } ?? 0
        } else if running != nil || layout && restart && layer.animation(forKey: heightKey) != nil,
          let live = layer.presentation()?.value(forKeyPath: key) as? NSNumber
        {
          let displayed = CGFloat(live.doubleValue)
          if let correction {
            start = from + correction
          } else {
            start = base.map { from + displayed - $0 } ?? displayed
          }
        }
        let animation = timing.animation(key, from: start, to: to, now: now)
        if timing.duration == 0 { animation.beginTime = now }
        animation.isAdditive = base != nil
        if key == "opacity" { fadeShadows(animation) }
        watchMotion(host, id, animation)
        layer.add(animation, forKey: name)
      }
      if row.transitions & 2 != 0 {
        update("opacity", old.opacity, view.alphaValue, row.opacity_timing)
      }
      // Keep the scale correction and authored translation on separate
      // channels. Both add offsets to the new model, so the window or split
      // may move without the presentation fighting its layout.
      let size = view.bounds.size
      // A box with a zero factor was not placed, so it grows in its new place.
      let hidden = old.row.scale == 0 || old.row.scale_y == 0
      // One pose holds an angle, a scale and a size that change together.
      let poses = row.transitions & 128 != 0 || row.transitions & 9 == 9
      let boxClock = MacLayoutViewport.enabled ? row.boxTiming : nil
      var shift = row.transitions & 16 != 0 ? old.wrapperShift : .zero
      if row.transitions & 16 != 0, let (content, origin) = old.content {
        let now = Self.scrolled(content)
        shift.x += origin.x - now.x
        shift.y += origin.y - now.y
      }
      let start = old.shown.offsetBy(dx: shift.x, dy: shift.y)
      let movingBox =
        boxClock.map { $0.duration + $0.delay > 0 } == true && !hidden && !viewportChanged
        && view.superview === old.parent && showsPlacement(view, from: start, in: snapshot)
      if let timing = boxClock {
        let whole = row.transitions & 16 != 0
        if !movingBox {
          Self.clearLayout(layer)
          if !whole { around.mirror(view, host) }
        } else if !whole, !poses, old.size.height == size.height, old.row.factors != row.factors,
          let height = layer.animation(forKey: heightKey)?.copy() as? CABasicAnimation,
          let from = height.fromValue as? CGFloat, let to = height.toValue as? CGFloat
        {
          // Keep the resize clock and any layout movement. Replace only the scale's share.
          let key = "exact.layout.position.y"
          let move = layer.animation(forKey: key) as? CABasicAnimation
          func adjusted(_ h: CGFloat, _ value: Any?) -> CGFloat {
            let sample = CGSize(width: size.width, height: h)
            let before = old.row.offset(sample).y - old.row.offset(size).y
            let after = row.offset(sample).y - row.offset(size).y
            return (value as? CGFloat ?? 0) + after - before
          }
          height.keyPath = "position.y"
          height.isAdditive = true
          height.fromValue = adjusted(from, move?.fromValue)
          height.toValue = adjusted(to, move?.toValue)
          layer.add(height, forKey: key)
          around.mirror(view, host)
        } else if whole || old.size.height != size.height {
          // Layout is the box before the authored transform. Moving an
          // ancestor changes neither these local coordinates nor their clock.
          let before = old.row.offset(old.size)
          // Apply the new scale at the old size. A combined pose already follows the size.
          let after = row.offset(poses ? size : old.size)
          let x = shift.x + old.position.x - layer.position.x - before.x + after.x
          let y = shift.y + old.position.y - layer.position.y - before.y + after.y
          var base = old.position.y + old.correction.y
          let jumps = !whole && !poses && old.row.factors != row.factors
          if jumps, let shown = layer.presentation()?.bounds.size {
            // An interrupted position includes the old scale at the displayed height.
            // Replace only its share of the unfinished resize.
            base += old.row.offset(shown).y - before.y - (row.offset(shown).y - after.y)
          }
          update("position.y", y, 0, timing, relativeTo: base, layout: true, restart: jumps)
          update("bounds.size.height", old.size.height, size.height, timing, layout: true)
          if whole {
            update(
              "position.x", x, 0, timing, relativeTo: old.position.x + old.correction.x,
              layout: true)
            update("bounds.size.width", old.size.width, size.width, timing, layout: true)
          } else {
            around.mirror(view, host)
            around.follow(view, timing, now, host, snapshot)
          }
        }
      }
      if poses {
        MacPose.play(layer, from: old.row, to: row, now, resizes: boxClock != nil, still: still) {
          watchPose(host, id, layer, $0, $1)
        }
      } else if row.transitions & 1 != 0, hidden || size == old.size {
        let timing = row.scale_timing
        if old.row.factors != row.factors || timing.duration + timing.delay <= 0 {
          var from = old.row.factors
          var to = row.factors
          var base: CGFloat?
          let pivot = row.transitions & 32 != 0
          var move = CGPoint.zero
          if pivot {
            let before = old.row.offset(size)
            let after = row.offset(size)
            move = CGPoint(x: before.x - after.x, y: before.y - after.y)
          }
          // The keyframe already places its scale and centre. Animate just
          // the difference between that sample and the displayed pose.
          let incoming = macScaleKeyframes ? host.fades.scale(id, at: now, resting: to.x) : nil
          if old.keyframe.value != nil || incoming != nil, let live = layer.presentation() {
            let target = incoming.map { CGPoint(x: $0, y: $0) } ?? to
            // The pivot moves the placed centre even when a keyframe holds
            // the scale. Subtract the new keyframe's share of the position.
            if pivot {
              let share = row.centre(size, at: CGPoint(x: to.x - target.x, y: to.y - target.y))
              move.x += live.position.x - old.position.x - share.x
              move.y += live.position.y - old.position.y - share.y
            }
            let shown = Self.displayedScale(live, sign: old.keyframe.value ?? from.x)
            from = CGPoint(x: shown.x - target.x, y: shown.y - target.y)
            to = .zero
            base = 0
            Self.settleScale(view)
          }
          // Core Animation adds to the magnitude of a negative scale.
          let sign: CGFloat = macScaleKeyframes && (incoming ?? 0) < 0 ? -1 : 1
          // Both factors are one property. A change of either starts both again.
          update(
            "transform.scale.x", sign * from.x, to.x, timing, relativeTo: base, restart: true)
          update(
            "transform.scale.y", sign * from.y, to.y, timing, relativeTo: base, restart: true)
          if !pivot {
            move = row.centre(size, at: CGPoint(x: to.x - from.x, y: to.y - from.y))
          }
          update(
            "position.x", move.x, 0, timing, relativeTo: old.position.x,
            correction: boxClock != nil ? old.correction.x : nil, restart: true)
          update(
            "position.y", move.y, 0, timing, relativeTo: old.position.y,
            correction: boxClock != nil ? old.correction.y : nil, restart: true)
        }
      }
      // A pivot moves the centre on the clock of its scale, or of the size alone.
      let pivots = poses && row.transitions & 32 != 0
      if row.transitions & 4 != 0 || pivots {
        let timing =
          !pivots
          ? row.translate_timing
          : old.row.factors == row.factors ? boxClock ?? row.scale_timing : row.scale_timing
        // The box clock already accounts for the new percentage applied
        // to the change in size. Only the percentage itself changes here.
        let reference = movingBox ? old.size : size
        let x =
          CGFloat(old.row.tx - row.tx) + CGFloat(old.row.tx_pct - row.tx_pct) * 0.01
          * reference.width
        let y =
          CGFloat(old.row.ty - row.ty) + CGFloat(old.row.ty_pct - row.ty_pct) * 0.01
          * reference.height
        update("transform.translation.x", x, 0, timing, relativeTo: 0, clocked: poses)
        update("transform.translation.y", y, 0, timing, relativeTo: 0, clocked: poses)
      }
    }
  }
}

extension ExactSceneTransform {
  /// The clock of a box that takes its new place, or only its new height, on the way.
  var boxTiming: ExactSceneTransitionTiming? {
    transitions & 16 != 0 ? layout_timing : transitions & 8 != 0 ? height_timing : nil
  }
}

@inline(__always) private func watchMotion(_: some NSView, _: UInt32, _: CAAnimation) {}
@inline(__always) private func watchMotionFill<T>(_: T, _: CAAnimation) {}

@inline(__always) private func isPoseClock<T>(_: T) -> Bool { false }
@inline(__always) private func watchPose(
  _: some NSView, _: UInt32, _: CALayer, _: String, _: CABasicAnimation?
) {}
