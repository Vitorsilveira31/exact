import ObjectiveC
import UIKit

@inline(__always)
private func outerShadowLayers<T: UIView>(_: T, _: UInt32) -> [CALayer] { [] }
@inline(__always)
private func resizeShadows<T: UIView>(_: T, _: UInt32, with _: CALayer) -> [CALayer] { [] }
@inline(__always)
private func stopShadowPaths(_: some Sequence<CALayer>) {}
@inline(__always)
private func materialBackdropLayer(_: some UIView, _: UInt32) -> CALayer? { nil }
@inline(__always)
private func resizeGradient<T: UIView>(_: T, _: UInt32, with _: CALayer) -> [CALayer] { [] }
@inline(__always)
private func stopGradientEnds(_: some Sequence<CALayer>) {}

@MainActor private func applyGestureTransform(_: ExactSceneTransform, in _: some UIView) -> Bool {
  false
}

@inline(__always) private func stopLabel<T>(_: T) {}
@inline(__always) private func skipsTransitions(_: some UIView) -> Bool { false }

/// A row that trades places in one revision, and where its list showed the wrapper before.
struct RowMove {
  let row: UInt32
  let wrapper: UIView
  let list: UIView
  let frame: CGRect
  let visible: Bool
}

/// Where the visible part of a list shows a row.
@MainActor private func shownFrame(_ wrapper: UIView, in list: UIView) -> CGRect {
  wrapper.convert(wrapper.bounds, to: list).offsetBy(
    dx: -list.bounds.minX, dy: -list.bounds.minY)
}

@MainActor private func shows(_ frame: CGRect, in list: UIView) -> Bool {
  frame.intersects(CGRect(origin: .zero, size: list.bounds.size))
}

/// The caller holds the moves, so a refused revision leaves nothing behind.
@MainActor func captureRowMoves(_ host: SessionView, _ revision: SceneRevision, whole: Bool)
  -> [RowMove]
{
  guard !whole, let scene = host.snapshot,
    let transforms = TransformHost.attached(to: host), transforms.placesBoxes
  else { return [] }
  var moves: [RowMove] = []
  for node in revision.nodes where node.flags & SceneFlag.scrolls != 0 {
    guard let list = host.views[node.node] else { continue }
    let next = revision.children.dropFirst(Int(node.children_offset)).prefix(
      Int(node.children_count))
    let crossed = crossingRows(scene.children(node.node), next) { scene.role($0) == .listitem }
    for id in crossed {
      guard let wrapper = host.views[id] else { continue }
      let frame = shownFrame(wrapper, in: list)
      moves += scene.children(id).map {
        RowMove(
          row: $0, wrapper: wrapper, list: list, frame: frame, visible: shows(frame, in: list))
      }
    }
  }
  return moves
}

/// Runs once the list has staged the shift that keeps its rows in place on screen.
@MainActor func slideRows(_ host: SessionView, _ moves: [RowMove]) {
  guard !moves.isEmpty, let transforms = TransformHost.attached(to: host) else { return }
  let pixel = 1 / max(1, host.traitCollection.displayScale)
  for move in moves {
    let now = shownFrame(move.wrapper, in: move.list)
    let shift = CGPoint(x: move.frame.minX - now.minX, y: move.frame.minY - now.minY)
    // Rounding the rows and the shift apart can leave one pixel.
    guard move.visible || shows(now, in: move.list), hypot(shift.x, shift.y) > pixel * 1.01
    else { continue }
    transforms.slide(move.row, in: move.wrapper, by: shift, on: host)
  }
}

/// Session-owned model transforms.
@MainActor
final class TransformHost {
  private var active: Set<UInt32> = []
  private var policies: [UInt32: PresentationPolicy] = [:]
  fileprivate var placesBoxes: Bool { policies.values.contains { $0.row.transitions & 16 != 0 } }

  fileprivate func slide(
    _ row: UInt32, in wrapper: UIView, by shift: CGPoint, on session: SessionView
  ) {
    guard let policy = policies[row], policy.row.transitions & 16 != 0,
      policy.view?.superview === wrapper
    else { return }
    policy.finish(in: session, shift: shift)
  }

  fileprivate func detachPaint(_ id: UInt32) { policies[id]?.background?.detach() }
  private func clear(_ id: UInt32) { policies.removeValue(forKey: id)?.clear() }
  private struct Placement {
    let id: UInt32
    let layer: CALayer
    let parent: CALayer
    let y: CGFloat
    let height: CGFloat
  }
  private var tracksHeight = false
  private var placements: [ObjectIdentifier: Placement] = [:]
  fileprivate static let followKey = "exact.follow.position.y"

  fileprivate func remember(_ id: UInt32, _ layer: CALayer?, under parent: CALayer) {
    guard tracksHeight, let layer else { return }
    guard layer.superlayer === parent else {
      layer.removeAnimation(forKey: Self.followKey)
      return
    }
    let key = ObjectIdentifier(layer)
    if placements[key] == nil {
      placements[key] = Placement(
        id: id, layer: layer, parent: parent, y: layer.position.y, height: layer.bounds.height)
    }
  }

  func finish(in session: SessionView) {
    tracksHeight = false
    for policy in policies.values {
      policy.finish(in: session)
      if policy.row.transitions & 24 == 8 { tracksHeight = true }
    }
    guard !placements.isEmpty else { return }
    defer { placements.removeAll() }
    // A new placement supersedes any unfinished movement with the previous box.
    for item in placements.values
    where item.layer.position.y != item.y || item.layer.bounds.height != item.height
      || item.layer.superlayer !== item.parent
    {
      guard item.layer.animation(forKey: Self.followKey) != nil else { continue }
      for target in [item.layer] + outerShadowLayers(session, item.id) {
        target.removeAnimation(forKey: Self.followKey)
      }
    }
    // A row that moved by the change in height keeps its gap, including on reversal.
    // Copy the height track so that a shortened reverse and a delayed step stay in sync.
    for place in placements.values where place.height != place.layer.bounds.height {
      let box = place.layer
      guard box.superlayer === place.parent, (policies[place.id]?.row.transitions ?? 0) & 24 == 8
      else { continue }
      guard let height = box.animation(forKey: "exact.bounds.size.height") as? CABasicAnimation
      else { continue }
      let change = box.bounds.height - place.height
      for item in placements.values where item.parent === place.parent && item.id != place.id {
        let layer = item.layer
        guard layer.superlayer === item.parent, layer.position.y != item.y,
          layer.bounds.height == item.height, item.y >= place.y,
          abs(layer.position.y - item.y - change) < 0.5
        else { continue }
        guard layer.animation(forKey: "exact.position.y") == nil else { continue }
        for target in [layer] + outerShadowLayers(session, item.id) {
          copyHeight(
            height, to: target, key: Self.followKey, path: "position.y",
            end: target.position.y, height: box.bounds.height, share: 1)
        }
      }
    }
  }

  private static let token = NSObject()
  private static let assocKey = UnsafeRawPointer(Unmanaged.passUnretained(token).toOpaque())

  static func attached(to view: SessionView) -> TransformHost? {
    objc_getAssociatedObject(view, assocKey) as? TransformHost
  }

  static func ensure(on view: SessionView) -> TransformHost {
    if let existing = attached(to: view) { return existing }
    let host = TransformHost()
    objc_setAssociatedObject(view, assocKey, host, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return host
  }

  static func detach(from view: SessionView) {
    guard let host = attached(to: view) else { return }
    host.withoutActions {
      for id in host.active { host.applyMatrix(CATransform3DIdentity, to: id, on: view) }
    }
    for policy in host.policies.values { policy.clear() }
    objc_setAssociatedObject(view, assocKey, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  private func applyMatrix(_ matrix: CATransform3D, to id: UInt32, on session: SessionView) {
    session.views[id]?.layer.transform = matrix
    #if APPEARANCE
      if !session.layers.isEmpty, let paintLayer = session.independentPaint(id) {
        paintLayer.transform = matrix
      }
    #endif
    syncBoxShadowTransformHook(session, id, matrix)
  }

  private func applyRow(_ row: ExactSceneTransform, on session: SessionView) {
    let id = row.node
    let gesture = row.transitions & (1 | 4 | 128) != 0 && applyGestureTransform(row, in: session)
    var row = row
    // A photo can fade or resize while the handle supplies its transform.
    if gesture { row.transitions &= ~(1 | 4 | 32 | 128) }
    if row.touch_action != 0 || row.transitions != 0 {
      let policy = policies[id] ?? PresentationPolicy(row)
      policies[id] = policy
      policy.sync(row, in: session)
    } else {
      clear(id)
    }
    if gesture {
      active.remove(id)
      return
    }
    var dx = CGFloat(row.tx)
    var dy = CGFloat(row.ty)
    if row.tx_pct != 0 || row.ty_pct != 0 {
      let bounds =
        session.views[id]?.bounds.size ?? session.snapshot?.node(id).map {
          CGSize(width: CGFloat($0.width), height: CGFloat($0.height))
        } ?? .zero
      dx += CGFloat(row.tx_pct) * 0.01 * bounds.width
      dy += CGFloat(row.ty_pct) * 0.01 * bounds.height
    }
    var matrix = CATransform3DMakeTranslation(dx, dy, CGFloat(row.tz))
    if row.angle != 0 {
      matrix = CATransform3DRotate(
        matrix, CGFloat(row.angle) * .pi / 180, CGFloat(row.axis_x), CGFloat(row.axis_y),
        CGFloat(row.axis_z))
    }
    matrix = CATransform3DScale(matrix, CGFloat(row.scale), CGFloat(row.scale_y), 1)
    setTransform(matrix, to: id, on: session)
    // The first frame must commit the model and its transform animations together.
    if row.transitions & (5 | 32 | 128) != 0 {
      policies[id]?.finish(in: session, transformsOnly: true)
    }
  }

  private func setTransform(_ matrix: CATransform3D, to id: UInt32, on session: SessionView) {
    if CATransform3DIsIdentity(matrix) {
      active.remove(id)
    } else {
      active.insert(id)
    }
    applyMatrix(matrix, to: id, on: session)
  }

  func sync(_ id: UInt32, on session: SessionView) {
    if let row: ExactSceneTransform = session.snapshot?.row(id, .transform) {
      withoutActions { applyRow(row, on: session) }
    } else {
      retire(id, on: session)
    }
  }

  // A tier change may mount or retire many views inside the same frame.
  private func withoutActions(_ body: () -> Void) {
    if CATransaction.disableActions() { return body() }
    CATransaction.begin()
    CATransaction.setDisableActions(true)
    defer { CATransaction.commit() }
    body()
  }

  func applyDelta(_ revision: SceneRevision, on session: SessionView) {
    withoutActions {
      for p in revision.positions {
        let matrix = CATransform3DMakeTranslation(CGFloat(p.tx), CGFloat(p.ty), 0)
        setTransform(matrix, to: p.node, on: session)
      }
      for r in revision.removals where r.table == SceneTable.transform.rawValue {
        let id = UInt32(truncatingIfNeeded: r.key)
        retire(id, on: session)
        session.shapeCorners(id)
      }
      for row in revision.transforms {
        applyRow(row, on: session)
        session.shapeCorners(row.node)
      }
    }
  }

  /// A gesture can take the layer before the old transform row is removed.
  @discardableResult
  func release(_ id: UInt32) -> Bool {
    clear(id)
    return active.remove(id) != nil
  }

  func retire(_ id: UInt32, on session: SessionView, keepingDisplay: Bool = false) {
    if release(id) && !keepingDisplay {
      withoutActions { applyMatrix(CATransform3DIdentity, to: id, on: session) }
    }
  }

  func resetRecycled(_ id: UInt32, _ view: UIView) {
    release(id)
    view.layer.removeAnimation(forKey: Self.followKey)
    if !CATransform3DIsIdentity(view.layer.transform) {
      withoutActions { view.layer.transform = CATransform3DIdentity }
    }
  }
}

@MainActor func resetRowPlacement(_ host: SessionView, _ layer: CALayer) {
  layer.removeAnimation(forKey: TransformHost.followKey)
}

@MainActor func rememberPlacement(_ host: SessionView, _ id: UInt32, _ parent: CALayer) {
  guard let presenter = TransformHost.attached(to: host) else { return }
  presenter.remember(id, host.views[id]?.layer, under: parent)
  #if APPEARANCE
    presenter.remember(id, host.layers[id], under: parent)
  #endif
}

private func copyHeight(
  _ heightTrack: CABasicAnimation, to layer: CALayer, key: String, path: String,
  end: CGFloat, height: CGFloat, share: CGFloat
) {
  guard let track = heightTrack.copy() as? CABasicAnimation,
    let start = track.fromValue as? CGFloat, let finish = track.toValue as? CGFloat
  else { return }
  track.keyPath = path
  track.fromValue = end + (start - height) * share
  track.toValue = end + (finish - height) * share
  layer.add(track, forKey: key)
}

extension SessionView {
  func tryApplyTransformOnly(_ revision: SceneRevision, tables: UInt64, whole: Bool) -> Bool {
    func mounted(_ id: UInt32, removing: Bool) -> Bool {
      guard views[id] != nil else { return false }
      if !removing { return true }
      guard let snapshot, let node = snapshot.node(id) else { return false }
      return snapshot.tier(node) == .view
    }
    let positions = revision.positions
    let direct =
      !whole && tables == (UInt64(1) << UInt64(SceneTable.transform.rawValue))
      && positions.allSatisfy { mounted($0.node, removing: $0.tx == 0 && $0.ty == 0) }
    guard direct, revision.transforms.allSatisfy({ views[$0.node] != nil }) else { return false }
    for r in revision.removals where r.table == SceneTable.transform.rawValue {
      if !mounted(UInt32(truncatingIfNeeded: r.key), removing: true) { return false }
    }
    let host = TransformHost.ensure(on: self)
    host.applyDelta(revision, on: self)
    host.finish(in: self)
    if positions.isEmpty { reapplyMotionTransformsHook(self, revision) }
    return true
  }

  func applyTransformDelta(_ revision: SceneRevision) {
    if !revision.positions.isEmpty || !revision.transforms.isEmpty
      || revision.removals.contains(where: { $0.table == SceneTable.transform.rawValue })
    {
      TransformHost.ensure(on: self).applyDelta(revision, on: self)
    }
    TransformHost.attached(to: self)?.finish(in: self)
  }

  func cornerCurve(_ id: UInt32) -> CALayerCornerCurve {
    let row: ExactSceneTransform? = snapshot?.row(id, .transform)
    return (row?.continuous ?? 0) != 0 ? .continuous : .circular
  }

  func syncTransform(_ id: UInt32) {
    if let snapshot, snapshot.row(id, .transform) as ExactSceneTransform? != nil {
      TransformHost.ensure(on: self).sync(id, on: self)
    } else {
      TransformHost.attached(to: self)?.retire(id, on: self)
    }
  }

  func retireTransform(_ id: UInt32, keepingDisplay: Bool = false) {
    TransformHost.attached(to: self)?.retire(id, on: self, keepingDisplay: keepingDisplay)
  }

  func resetRecycledTransformView(_ id: UInt32, _ view: UIView) {
    stopLabel(view.layer)
    TransformHost.attached(to: self)?.resetRecycled(id, view)
  }

  func detachTransformHost() {
    TransformHost.detach(from: self)
  }
}

// A pan must fail before the nearest scroller starts on a permitted axis.
// Taps, custom gestures and controls are independent of scroll arbitration.
@MainActor
class ScrollPolicyPan: UIPanGestureRecognizer, UIGestureRecognizerDelegate {
  static func interruptsContact(_ old: UInt32, _ next: UInt32) -> Bool {
    (old ^ next) & 63 != 0
  }

  var policy: UInt32 = 0

  func accepts(_ direction: CGPoint) -> Bool {
    switch policy & 3 {
    case 2: return abs(direction.y) > abs(direction.x)
    case 3: return abs(direction.x) > abs(direction.y)
    default: return policy & 3 == 1
    }
  }

  @discardableResult func retire() -> (() -> Void)? { nil }

  override func canPrevent(_ other: UIGestureRecognizer) -> Bool {
    guard let scroll = other.view as? UIScrollView else { return false }
    return scroll.panGestureRecognizer === other || scroll.pinchGestureRecognizer === other
  }

  func gestureRecognizer(
    _ gestureRecognizer: UIGestureRecognizer, shouldBeRequiredToFailBy other: UIGestureRecognizer
  ) -> Bool { canPrevent(other) }

  func gestureRecognizerShouldBegin(_ gestureRecognizer: UIGestureRecognizer) -> Bool {
    let v = velocity(in: nil)
    return accepts(v == .zero ? translation(in: nil) : v)
  }

  func gestureRecognizer(
    _ gestureRecognizer: UIGestureRecognizer,
    shouldRecognizeSimultaneouslyWith other: UIGestureRecognizer
  ) -> Bool { !canPrevent(other) }
}

@MainActor
private final class PresentationPolicy {
  weak var view: UIView?
  var pan: ScrollPolicyPan?
  private var panGeneration: UInt32?
  var row: ExactSceneTransform
  var background: BackgroundTransition?
  private var previous: [ObjectIdentifier: [String: CGFloat]] = [:]
  private var layers: [CALayer] = []
  private var shadows: [CALayer] = []
  /// The layers inside the face that a transition of its size resizes.
  private var fills: [CALayer] = []
  private let keys = [
    "transform.scale.x", "transform.scale.y", "opacity", "transform.translation.x",
    "transform.translation.y", "bounds.size.height", "position.y", "bounds.size.width",
    "position.x", "transform.rotation.z",
  ]
  init(_ row: ExactSceneTransform) { self.row = row }

  @discardableResult func clear() -> (() -> Void)? {
    let interruption = pan?.retire()
    if let pan {
      view?.removeGestureRecognizer(pan)
    }
    pan = nil
    panGeneration = nil
    clearAnimations()
    return interruption
  }

  private func clearAnimations() {
    background?.cancel()
    background = nil
    for key in keys {
      for layer in layers { layer.removeAnimation(forKey: "exact." + key) }
      for shadow in shadows { shadow.removeAnimation(forKey: "exact." + key) }
      for fill in fills { fill.removeAnimation(forKey: "exact." + key) }
    }
    stopShadowPaths(shadows)
    stopShadowPaths(fills)
    stopGradientEnds(fills)
    shadows.removeAll()
    fills.removeAll()
    layers.removeAll()
    previous.removeAll()
  }

  func sync(_ next: ExactSceneTransform, in host: SessionView) {
    let target = host.views[next.node]
    let generation = next.touch_action & 4 != 0 ? host.snapshot?.node(next.node)?.generation : nil
    var interrupt: (() -> Void)?
    if target !== view || ScrollPolicyPan.interruptsContact(row.touch_action, next.touch_action)
      || generation != panGeneration
    {
      let disabled =
        target === view && next.touch_action & 4 == 0
        && panGeneration == host.snapshot?.node(next.node)?.generation
      let pending = clear()
      if disabled { interrupt = pending }
    } else if row.transitions != next.transitions {
      // A pan handler can turn easing off during the drag without losing its contact.
      clearAnimations()
    }
    row = next
    if row.transitions & 64 != 0 {
      if background == nil { background = BackgroundTransition() }
      background?.configure(row.background_timing)
    }
    view = target
    if let target, row.touch_action & 7 != 0, pan == nil {
      let gate = makePolicyPan(row.touch_action, in: host, node: row.node)
      gate.delegate = gate
      gate.cancelsTouchesInView = row.touch_action & 4 != 0
      target.addGestureRecognizer(gate)
      pan = gate
      panGeneration = generation
    }
    // A new start band applies to the next contact without retiring this one.
    pan?.policy = row.touch_action
    // The action can synchronously install another policy.
    interrupt?()
  }

  // Commit model values first. Only changes to an existing model value animate.
  // A replacement takes its starting point from the displayed presentation.
  // `shift` is how far the wrapper of a row has moved from where the list showed it.
  func finish(in host: SessionView, transformsOnly: Bool = false, shift: CGPoint = .zero) {
    let still = skipsTransitions(host)
    var next: [CALayer] = []
    if let view { next.append(view.layer) }
    #if APPEARANCE
      if let paint = host.layers[row.node] { next.append(paint) }
    #endif
    if layers != next {
      previous.removeAll()
      layers = next
    }
    if !transformsOnly, let background, let target = layers.last {
      background.painted(target, reduced: UIAccessibility.isReduceMotionEnabled, still: still) {
        watchMotion(host, row.node, $0)
      }
    }
    if row.transitions == 64 { return }
    // Outer shadows are siblings of the face and play copies of its tracks. A new one joins them.
    let face = faceLayer(layers)
    let outer = outerShadowLayers(host, row.node)
    let joining = outer.filter { !shadows.contains($0) }
    if !joining.isEmpty {
      for key in keys {
        guard let track = face?.animation(forKey: "exact." + key) else { continue }
        for shadow in joining { shadow.add(track, forKey: "exact." + key) }
      }
    }
    shadows = outer
    for layer in layers {
      guard row.transitions != 0 else { continue }
      let id = ObjectIdentifier(layer)
      if inheritsPose(host, layer, layers) {
        // Rejoining the parent must not restart a curve from stale sibling values.
        previous[id] = previous[ObjectIdentifier(layers[0])]
        continue
      }
      var values = previous[id] ?? [:]
      let now = layer.convertTime(CACurrentMediaTime(), from: nil)
      func update(
        _ key: String, _ value: CGFloat, _ timing: ExactSceneTransitionTiming, layout: Bool = false,
        restart: Bool = false, reverses: Bool = true, followsHeight: Bool = false,
        displacement: CGFloat = 0
      ) {
        let old = values.updateValue(value, forKey: key)
        let name = "exact." + key
        // The face alone supplies the starting point on reversal.
        let mirrors = layer === face ? shadows : []
        func cancel() {
          layer.removeAnimation(forKey: name)
          for shadow in mirrors { shadow.removeAnimation(forKey: name) }
        }
        if UIAccessibility.isReduceMotionEnabled || timing.disabled { return cancel() }
        // With no transition in flight, presentation can already mirror the new
        // model. Sample it only when interrupting our previous animation.
        let previous = layer.animation(forKey: name) as? CABasicAnimation
        let joins = restart && previous != nil
        if !layout && old == value && !joins { return }
        if timing.duration + timing.delay <= 0 { return cancel() }
        guard let old, old + displacement != value || joins else { return }
        if still { return cancel() }
        let live = previous == nil ? nil : layer.presentation()?.value(forKeyPath: key) as? CGFloat
        let from = (live ?? old) + displacement
        // Reversing during the delay can return to the value still on screen.
        if !layout && timing.curve != 5 && from == value { return cancel() }
        let animation = timing.animation(
          key, from: from, to: value, now: now, replacing: layout || !reverses ? nil : previous)
        // Core Animation substitutes the transaction duration for a zero-length reversal.
        guard animation.duration > 0 else { return cancel() }
        if timing.delay == 0 && !followsHeight && (transformsOnly || key == "opacity") {
          animation.beginTime = 0
        }
        for shadow in mirrors { shadow.add(animation, forKey: name) }
        watchMotion(host, row.node, animation)
        layer.add(animation, forKey: name)
      }
      if transformsOnly {
        let scale = CGPoint(x: CGFloat(row.scale), y: CGFloat(row.scale_y))
        let changingScale = values[keys[0]] != scale.x || values[keys[1]] != scale.y
        // Both factors are one property. A change of either starts both again,
        // and only a return to both start values takes the shorter way back.
        let reverses = zip(keys, [scale.x, scale.y]).allSatisfy { key, value in
          let active = layer.animation(forKey: "exact." + key) as? CABasicAnimation
          return active?.reverses(to: value) ?? (values[key] == value)
        }
        if row.transitions & 33 == 33 {
          // Translation is the scale pivot correction. A resized box with the same
          // scale takes its new offset with its size, without moving the pivot.
          let resizes = !changingScale && !row.scale_timing.disabled
          let grows = row.transitions & 8 != 0
          for (key, value, size) in [
            (keys[3], layer.transform.m41, ExactSceneTransitionTiming()),
            (keys[4], layer.transform.m42, grows ? row.height_timing : .init()),
          ] {
            let timing = resizes ? size : row.scale_timing
            update(
              key, value, timing, restart: changingScale, reverses: reverses,
              followsHeight: resizes)
          }
        }
        // A pivot without a scale transition records the scale to tell when it changes.
        if row.transitions & 33 != 0 {
          for (key, value) in zip(keys, [scale.x, scale.y]) {
            update(key, value, row.scale_timing, restart: changingScale, reverses: reverses)
          }
        }
        if row.transitions & 128 != 0 {
          let degrees = row.axis_z < 0 ? -row.angle : row.angle
          update(keys[9], CGFloat(degrees) * .pi / 180, row.rotate_timing)
        }
        if row.transitions & 4 != 0 {
          update(keys[3], layer.transform.m41, row.translate_timing)
          update(keys[4], layer.transform.m42, row.translate_timing)
        }
      } else {
        if row.transitions & 2 != 0 { update(keys[2], CGFloat(layer.opacity), row.opacity_timing) }
        if row.transitions & 16 != 0 {
          cancelFoldAnimations(host, layer, verticalOnly: false)
          update(keys[5], layer.bounds.height, row.layout_timing, layout: true)
          update(keys[6], layer.position.y, row.layout_timing, layout: true, displacement: shift.y)
          update(keys[7], layer.bounds.width, row.layout_timing, layout: true)
          update(keys[8], layer.position.x, row.layout_timing, layout: true, displacement: shift.x)
        } else if row.transitions & 8 != 0 {
          cancelFoldAnimations(host, layer, verticalOnly: true)
          update(keys[5], layer.bounds.height, row.height_timing)
          update(keys[6], layer.position.y, row.height_timing)
          if row.transitions & 33 == 32 {
            let key = "exact." + keys[4]
            for target in [layer] + (layer === face ? shadows : []) {
              if row.ty_pct != 0,
                let track = layer.animation(forKey: "exact." + keys[5]) as? CABasicAnimation
              {
                copyHeight(
                  track, to: target, key: key, path: keys[4],
                  end: layer.transform.m42, height: layer.bounds.height,
                  share: CGFloat(row.ty_pct) * 0.01)
              } else {
                target.removeAnimation(forKey: key)
              }
            }
          }
        }
      }
      previous[id] = values
    }
    if !transformsOnly, row.transitions & 24 != 0, let face {
      fills =
        resizeNestedPaint(layers, with: face) + resizeGradient(host, row.node, with: face)
        + resizeShadows(host, row.node, with: face)
      if let material = materialBackdropLayer(host, row.node) {
        cancelFoldAnimations(host, material, verticalOnly: row.transitions & 16 == 0)
        material.followSize(of: face)
        fills.append(material)
      }
    }
  }
}

@MainActor @inline(__always)
private func cancelFoldAnimations<T: UIView>(_: T, _: CALayer, verticalOnly: Bool) {}

@MainActor func detachBackgroundPaint(_ host: SessionView, _ id: UInt32) {
  TransformHost.attached(to: host)?.detachPaint(id)
}

@inline(__always) private func inheritsPose(_: some UIView, _: CALayer, _: [CALayer]) -> Bool {
  false
}
@inline(__always) private func resizeNestedPaint(
  _: some BidirectionalCollection<CALayer>, with _: CALayer
) -> [CALayer] { [] }
@_transparent private func faceLayer(_ layers: some BidirectionalCollection<CALayer>)
  -> CALayer?
{ layers.last }

@inline(__always) private func watchMotion(_: some UIView, _: UInt32, _: CAAnimation) {}
