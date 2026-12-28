import AppKit

@MainActor
func isLocalDropHit(_ box: SceneBoxView) -> Bool {
  guard LocalLinkTransfer.hitOwner.get() != nil, let host = box.enclosingSessionView() else {
    return false
  }
  return LocalLinkTransfer.takesHit(host, box.nodeId)
}

extension SessionView {
  // AppKit supplies window coordinates. Conversion through the actual views
  // accounts for flipped coordinates, enclosing scroll views and the toolbar.
  func localLinkDrop(_ sender: NSDraggingInfo, commit: Bool) -> Bool? {
    guard let item = macLocalTransfer(sender) else {
      return fileDrops.route(sender, on: self, commit: commit)
    }
    fileDrops.begin()
    guard !item.ended, let root = activePointerRoot(in: sender.draggingDestinationWindow)
    else { return false }
    func leave() {
      if commit {
        item.end()?.finish()
      } else {
        item.preview?.finish()
      }
    }
    // The last clip movement can still be waiting for the run loop. Its action
    // chooses the insertion slot and can replace the scene under the pointer.
    guard session != nil, sender.draggingSourceOperationMask.contains(.copy),
      !commit || flushAppScrollReports(self, beforeDrop: true),
      !item.ended, activePointerRoot(in: sender.draggingDestinationWindow) === root,
      session != nil, let scene = snapshot
    else {
      leave()
      return false
    }
    guard let path = dropPath(sender.draggingLocation, root, scene, item, commit: commit) else {
      leave()
      return nil
    }
    if commit {
      let taken = item.commit(path, on: self, scene: scene)
      return path.hasReceiver ? taken : nil
    }
    item.propose(path, on: self, root: root, scene: scene)
    return path.hasReceiver ? path.receiver != nil : nil
  }

  func dropPath(
    _ point: NSPoint, _ root: NSView, _ scene: Snapshot, _ item: LocalLinkTransfer, commit: Bool
  ) -> DropPath? {
    if let path = macSidebarDropPath(self, point, root, scene, item, commit: commit) { return path }
    let client = root.convert(point, from: nil)
    var hit = LocalLinkTransfer.hitOwner.withValue(ObjectIdentifier(self)) {
      contentHit(at: point)
    }
    var path = DropPath(hitRoot: hit != nil)
    while let current = hit, current !== root {
      if macFieldNodeId(current) != nil {
        return nil
      }
      let owner =
        (current as? SceneBoxView)?.nodeId
        ?? macScrollDocumentContainer(current).flatMap(macScrollDocumentNode)
      if let id = owner, views[id] === current {
        path.include(id, scene, item, client: client) {
          DropPath.offset(
            current.convert(point, from: nil), in: current.bounds, flipped: current.isFlipped)
        }
      }
      hit = current.superview
    }
    return path
  }

  override func draggingEnded(_ sender: NSDraggingInfo) {
    fileDrops.ended(sender)
    exitLocalDrag(sender)
  }

  func exitLocalDrag(_ sender: NSDraggingInfo?) {
    fileDrops.exit(sender)
    // Entering a registered spring link also exits the window destination.
    // Let that handoff update the existing path before treating it as an exit.
    guard let window = sender?.draggingDestinationWindow,
      // A sidebar puts the page inside the content view of its window.
      let root = window === self.window ? self : window.contentView,
      let item = macLocalTransfer(sender)
    else { return }
    (item.preview as? LinkPreview)?.exitAfterHandoff(from: root)
  }

  func postLocalDrag(_ id: UInt32, _ kind: SceneNativeEvent, _ wire: String, _ scene: Snapshot)
    -> Bool
  {
    guard let session, !retired, let node = scene.node(id) else { return false }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: id, generation: node.generation)
    guard postAppNativeEvent(session, target, kind.rawValue, wire, scene) else { return false }
    take()
    return true
  }
}
