import AppKit

extension SessionView {
  /// The presses of a double-click have already run and can have removed or disabled the element.
  func postDoubleClick(_ id: UInt32, generation: UInt32) {
    flushPendingFocusOut()
    guard let session, let snapshot else { return }
    func accepts() -> Bool {
      self.session == session && self.snapshot === snapshot && !snapshot.inert(id)
        && snapshot.node(id).map {
          $0.generation == generation && $0.flags & SceneFlag.disabled == 0
        } == true
    }
    guard accepts(), prepareAppFieldPress(self, accepts) else { return }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: id, generation: generation)
    if postAppNativeEvent(session, target, SceneNativeEvent.doubletap.rawValue, "", snapshot) {
      activateNativeModules(self)
      take()
    }
  }
}

extension SceneIdentifiedView {
  /// AppKit sends a release to the view that the click went down in, and a view without a use for
  /// it passes it on to the one around it. The nearest element with a `dblclick` takes the second.
  override func mouseUp(with event: NSEvent) {
    guard event.clickCount == 2, let host = clickHost, let snapshot = host.snapshot,
      let id = (self as? SceneLayerNode)?.nodeId
        ?? host.views.first(where: { $0.value === self })?.key,
      let row: ExactScenePointerTarget = snapshot.row(id, .pointertarget), row.up & 2 != 0,
      let node = snapshot.node(id),
      let hit = host.contentHit(at: event.locationInWindow, in: window?.contentView),
      hit.isDescendant(of: self), macMovesWindow(hit, unless: self) != true
    else { return super.mouseUp(with: event) }
    host.postDoubleClick(id, generation: node.generation)
  }

  private var clickHost: SessionView? {
    for view in sequence(first: self as NSView, next: \.superview) {
      if let box = view as? SceneBoxView { return box.enclosingSessionView() }
      if let host = view as? SessionView { return host }
    }
    return nil
  }
}
