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
  func localLinkDrop(_ sender: NSDraggingInfo, commit: Bool) -> NSDragOperation? {
    guard let item = macLocalTransfer(sender) else {
      return fileDrops.route(sender, on: self, commit: commit).map { $0 ? .copy : [] }
    }
    fileDrops.begin()
    guard !item.ended, let root = activePointerRoot(in: sender.draggingDestinationWindow)
    else { return [] }
    func leave() {
      if commit {
        item.end()?.finish()
      } else {
        item.preview?.finish()
      }
    }
    // The last clip movement can still be waiting for the run loop. Its action
    // chooses the insertion slot and can replace the scene under the pointer.
    let operation: NSDragOperation = item.moves ? .move : .copy
    guard session != nil, sender.draggingSourceOperationMask.contains(operation),
      !commit || flushAppScrollReports(self, beforeDrop: true),
      !item.ended, activePointerRoot(in: sender.draggingDestinationWindow) === root,
      session != nil, let scene = snapshot, item.belongs(to: self, scene)
    else {
      leave()
      return []
    }
    guard let path = dropPath(sender.draggingLocation, root, scene, item, commit: commit) else {
      leave()
      return item.confined ? [] : nil
    }
    let accepted: Bool
    if commit {
      accepted = item.commit(path, on: self, scene: scene)
    } else {
      item.propose(path, on: self, root: root, scene: scene)
      accepted = path.receiver != nil
    }
    if accepted { return operation }
    return path.hasReceiver || item.confined ? [] : nil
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

  func postLocalDrag(
    _ id: UInt32, _ kind: SceneNativeEvent, _ wire: String, _ scene: Snapshot, request: UInt64 = 0
  )
    -> Bool
  {
    guard let session, !retired, let node = scene.node(id) else { return false }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: id, generation: node.generation)
    let delivered = postAppNativeEventWithRequest(
      session, target, kind.rawValue, request, wire, scene)
    if delivered || !macCoreOffMain { take() }
    return delivered
  }
}
