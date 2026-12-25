import AppKit

@MainActor func macNativeView(_ kind: UInt32, _ old: NSView?) -> NSView? {
  guard kind == SceneKind.nativeview.rawValue else { return nil }
  return old as? SceneNativeViewContainer ?? SceneNativeViewContainer(frame: .zero)
}

@MainActor func macNativeKeyView(_ view: NSView) -> NSView? {
  guard let container = view as? SceneNativeViewContainer, !container.blocked,
    let instance = container.instance, let key = instance.keyView,
    key.isDescendant(of: instance.view)
  else { return nil }
  return key
}

// A module can install or replace its key view between scene revisions.
// Check just the native slots on traversal, including those initially empty.
@MainActor struct MacNativeKeyViews {
  private struct Stop {
    let id: UInt32
    weak var target: NSView?
    let occupied: Bool
  }
  private var stops: [Stop] = []

  func changed(_ resolve: (UInt32) -> NSView?) -> Bool {
    stops.contains { ($0.occupied && $0.target == nil) || resolve($0.id) !== $0.target }
  }

  mutating func reset() { stops.removeAll(keepingCapacity: true) }

  mutating func record(_ id: UInt32, in host: SessionView, target: NSView?) {
    if host.views[id] is SceneNativeViewContainer {
      stops.append(Stop(id: id, target: target, occupied: target != nil))
    }
  }
}

private func macModule(_ view: NSView) -> NSView? {
  sequence(first: view, next: \.superview).first { $0 is SceneNativeViewContainer }
}

/// Whether a module links two controls of its own.
func macModuleHolds(_ view: NSView, _ next: NSView) -> Bool {
  next !== view && macModule(view).map(next.isDescendant(of:)) == true
}

/// The native view outside the Tab order that `view` is about to leave.
@MainActor func macNativeTabOrigin(
  _ host: SessionView, _ snapshot: Snapshot, _ view: NSView, forward: Bool
) -> UInt32? {
  guard let container = macModule(view),
    let id = host.views.first(where: { $0.value === container })?.key,
    (macTabRank(snapshot, id) ?? 0) < 0
  else { return nil }
  // The module can have another control of its own in this direction.
  let next = forward ? view.nextValidKeyView : view.previousValidKeyView
  return next.map { macModuleHolds(view, $0) } == true ? nil : id
}

/// AppKit's own controls follow their links before their window has a say, and a dialog and a
/// popover have plain windows.
@MainActor func prepareMacNativeTab(_ host: SessionView, _ event: NSEvent) {
  guard event.type == .keyDown, event.keyCode == 48, event.window === macInputWindow(host)
  else { return }
  host.rebuildKeyViewLoopIfNeeded()
  let forward = !event.modifierFlags.contains(.shift)
  guard let owner = event.window, let snapshot = host.snapshot,
    let responder = owner.firstResponder as? NSView
  else { return }
  let view = (responder as? NSTextView)?.delegate as? NSTextField ?? responder
  guard let id = macNativeTabOrigin(host, snapshot, view, forward: forward),
    let stop = host.contentStop(beside: id, in: snapshot, owner, forward: forward)
  else { return }
  // Link a module outside the cycle to its neighbour for this move alone.
  (forward ? view : stop).nextKeyView = forward ? stop : view
  host.keyViewLoopDirty = true
}

// A native child can choose its initial viewport when it enters a window.
// Give it the logical bounds even if the container's frame is scaled.
@MainActor func placeNewMacNativeView(
  _ view: NSView, _ frame: CGRect, _ id: UInt32, _ snapshot: Snapshot
) -> Bool {
  guard let container = view as? SceneNativeViewContainer, container.superview == nil else {
    return false
  }
  _ = placeMacView(container, frame, id, snapshot)
  container.fitChild()
  return true
}

@MainActor func configureMacNativeView(
  _ view: NSView, _ host: SessionView, _ node: ExactSceneNode, _ blocked: Bool
) throws -> Bool {
  guard let container = view as? SceneNativeViewContainer else { return false }
  container.blocked = blocked
  container.setAccessibilityIdentifier(host.testIds[node.node] ?? "")
  if let snapshot = host.snapshot {
    container.applyNativeClip(snapshot.row(node.node, .cliprect), snapshot.row(node.node, .paint))
  }
  try host.syncNativeViewFace(node.node)
  return true
}

extension SceneNativeViewContainer {
  func applyNativeClip(_ clip: ExactSceneClipRect?, _ paint: ExactScenePaint?) {
    if clipsToBounds != (clip != nil) { clipsToBounds = clip != nil }
    guard let clip else {
      if layer?.mask != nil { layer?.mask = nil }
      return
    }
    let mask = layer?.mask as? CAShapeLayer ?? CAShapeLayer()
    mask.frame = bounds
    mask.path = SceneBoxView.clipPath(clip, paint: paint)
    if let window { mask.contentsScale = macRasterScale(self, window.backingScaleFactor) }
    if layer?.mask !== mask { layer?.mask = mask }
  }
}

@MainActor func retireMacNativeView(_ view: NSView) {
  (view as? SceneNativeViewContainer)?.teardown()
}

extension SessionView {
  // A newer revision can replace the node before the first apply unwinds.
  func deferNativeView(_ container: SceneNativeViewContainer, _ id: UInt32) {
    let nonce = container.nonce
    queueNativeViewTurn(AppModuleHost.attached(to: self)) { [weak self, weak container] in
      guard let self, !retired, firstFrameTime != nil, let container,
        container.nonce == nonce, views[id] === container
      else { return }
      // A new view appears in its place, as it does inside an apply.
      CATransaction.begin()
      CATransaction.setDisableActions(true)
      defer { CATransaction.commit() }
      do {
        try syncNativeViewFace(id, accepted: true)
      } catch {
        presentRefusal(String(describing: error))
      }
    }
  }

  // A factory or setProps can emit before the current revision is acknowledged.
  // Recheck the mount when the main queue delivers it, including on row reuse.
  func deliverNativeViewEvent(nodeId: UInt32, kind: SceneNativeEvent, value: String) {
    guard let container = views[nodeId] as? SceneNativeViewContainer,
      let generation = snapshot?.node(nodeId)?.generation
    else { return }
    let nonce = container.nonce
    queueNativeViewTurn(AppModuleHost.attached(to: self)) { [weak self, weak container] in
      guard let self, !retired, let container, container.nonce == nonce else { return }
      flushPendingFocusOut()
      guard container.nonce == nonce, views[nodeId] === container else { return }
      _ = postNativeViewInput(nodeId, generation, kind, value)
    }
  }

  func postNativeViewInput(
    _ id: UInt32, _ generation: UInt32, _ kind: SceneNativeEvent, _ value: String
  ) -> Bool {
    guard !retired, let session, let snapshot, snapshot.node(id)?.generation == generation else {
      return false
    }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: id, generation: generation)
    guard postAppNativeEvent(session, target, kind.rawValue, value, snapshot) else { return false }
    take()
    return true
  }
}
