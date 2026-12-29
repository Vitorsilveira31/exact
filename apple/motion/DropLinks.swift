import UIKit

@MainActor
func bindLinkDestination(_ host: SessionView, _ view: UIView) {
  view.addInteraction(UIDropInteraction(delegate: host))
}

#if APPEARANCE
  // A drop uses the frontmost hit. Only a touch can give a control
  // behind a scroll surface first refusal over a pan.
  func resolvingLocalDrop(_ view: UIView) -> Bool {
    LocalLinkTransfer.hitOwner.get() != nil
  }

  // nil keeps ordinary hit testing. A clipped receiver must let the window
  // continue to the sibling visible through its mask.
  func localDropHit(_ view: UIView, clipped: Bool) -> Bool? {
    guard resolvingLocalDrop(view) else { return nil }
    if clipped { return false }
    guard let box = view as? SceneBox, let host = box.host,
      LocalLinkTransfer.takesHit(host, UInt32(clamping: box.tag))
    else { return nil }
    return cssCanReceive(box)
  }
#endif

/// `TabDrops` replaces this for an app with a tab that takes a drop.
@MainActor private func tabDropPath(
  _: some UIView, _: LocalLinkTransfer, _: UIDropSession, _: Snapshot, drops: Bool
) -> DropPath? { nil }

@MainActor private func finishCopyPreview(_: some UIView) {}
@MainActor private func fileItem(_: some UIView, _: UIDropSession) -> LocalLinkTransfer? { nil }
@MainActor private func acceptsFiles(
  _: some UIView, _: UIDropSession, _: DropPath, _: Snapshot
) -> Bool { false }
@MainActor private func importFiles(
  _: some UIView, _: UIDropSession, _: LocalLinkTransfer, _: DropPath, _: Snapshot
) {}

extension LocalLinkTransfer {
  var operation: UIDropOperation { moves ? .move : .copy }
}

extension SessionView: UIDropInteractionDelegate {
  // The preview still belongs to this drag if the move becomes ineligible.
  private func activeTransfer(_ session: UIDropSession) -> LocalLinkTransfer? {
    guard session.localDragSession != nil, session.items.count == 1 else { return nil }
    guard let item = session.items.first?.localObject as? LocalLinkTransfer, !item.ended,
      !item.confined || item.owner === self
    else { return nil }
    return item
  }

  func localItem(_ session: UIDropSession, over root: AnyObject? = nil) -> LocalLinkTransfer? {
    guard let item = activeTransfer(session) else { return nil }
    guard let scene = snapshot, item.belongs(to: self, scene),
      !item.moves || session.allowsMoveOperation
    else {
      if let root { item.exit(root) }
      return nil
    }
    return item
  }

  func dropInteraction(_ interaction: UIDropInteraction, canHandle session: UIDropSession) -> Bool {
    localItem(session) != nil || fileItem(self, session) != nil
  }

  private func localPath(
    _ interaction: UIDropInteraction, _ session: UIDropSession, _ item: LocalLinkTransfer,
    _ scene: Snapshot, drops: Bool = false
  ) -> DropPath {
    if localItem(session) != nil,
      let path = tabDropPath(self, item, session, scene, drops: drops)
    {
      return path
    }
    var path = DropPath()
    guard let root = interaction.view, let window = root.window else { return path }
    let point = session.location(in: window)
    var hit = LocalLinkTransfer.hitOwner.withValue(ObjectIdentifier(self)) {
      window.hitTest(point, with: nil)
    }
    guard hit?.isDescendant(of: root) == true else { return path }
    path.hitRoot = true
    // Split columns share the session viewport. A presented sheet has its own.
    let viewport = root.isDescendant(of: self) ? self : root
    let client = viewport.convert(point, from: window)
    while let view = hit {
      if view is UITextField || view is UITextView { return DropPath(hitRoot: true) }
      let id = UInt32(clamping: view.tag)
      if views[id] === view {
        path.include(id, scene, item, client: client) {
          DropPath.offset(view.convert(point, from: window), in: view.bounds)
        }
      }
      if view === root { break }
      hit = view.superview
    }
    if item.type == "Files" && !acceptsFiles(self, session, path, scene) {
      return DropPath(hitRoot: true)
    }
    return path
  }

  func dropInteraction(_ interaction: UIDropInteraction, sessionDidUpdate session: UIDropSession)
    -> UIDropProposal
  {
    finishCopyPreview(self)
    let item = localItem(session, over: interaction) ?? fileItem(self, session)
    guard let item, let scene = snapshot else {
      item?.exit(interaction)
      return UIDropProposal(operation: .forbidden)
    }
    let path = localPath(interaction, session, item, scene)
    item.propose(path, on: self, root: interaction, scene: scene)
    return UIDropProposal(
      operation: path.receiver == nil ? .forbidden : item.operation)
  }

  func dropInteraction(_ interaction: UIDropInteraction, sessionDidExit session: UIDropSession) {
    (activeTransfer(session) ?? fileItem(self, session))?.exit(interaction)
  }

  func dropInteraction(_ interaction: UIDropInteraction, sessionDidEnd session: UIDropSession) {
    (activeTransfer(session) ?? fileItem(self, session))?.exit(interaction)
  }

  func dropInteraction(_ interaction: UIDropInteraction, performDrop session: UIDropSession) {
    if let item = fileItem(self, session) {
      #if REPORTS
        flushReports()
      #endif
      guard fileItem(self, session) === item, let scene = snapshot else {
        item.end()?.finish()
        return
      }
      let path = localPath(interaction, session, item, scene, drops: true)
      importFiles(self, session, item, path, scene)
      return
    }
    performLocalDrop(session) { item, scene in
      self.localPath(interaction, session, item, scene, drops: true)
    }
  }

  func performLocalDrop(
    _ session: UIDropSession, _ path: (LocalLinkTransfer, Snapshot) -> DropPath
  ) {
    guard let item = localItem(session) else {
      activeTransfer(session)?.end()?.finish()
      return
    }
    #if REPORTS
      // A scroll action can move the receiver before the next run loop turn.
      flushReports()
    #endif
    guard localItem(session) === item, let scene = snapshot else {
      item.end()?.finish()
      return
    }
    _ = item.commit(path(item, scene), on: self, scene: scene)
  }

  func postLocalDrag(
    _ id: UInt32, _ kind: SceneNativeEvent, _ wire: String, _ scene: Snapshot, request: UInt64 = 0
  )
    -> Bool
  {
    guard let target = scene.nativeTarget(id) else { return false }
    return nativeInput(target, kind, request: request, value: wire)
  }
}
