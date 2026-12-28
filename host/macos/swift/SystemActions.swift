import AppKit

// A sheet has a separate responder chain. Its document owns the session.
extension NSView {
  fileprivate var cancelHost: SessionView? {
    guard let window else { return nil }
    for owner in sequence(first: window, next: { $0.sheetParent ?? $0.parent }) {
      if let document = owner as? ExactWindow { return document.sessionView }
    }
    return nil
  }

  fileprivate var offersCancel: Bool { cancelHost?.cancelTarget(from: self) != nil }

  fileprivate func cancelFromHere() -> Bool {
    guard let host = cancelHost, let scene = host.snapshot,
      let target = host.cancelTarget(from: self)
    else { return false }
    return host.performAccessiblePress(target.node) {
      host.snapshot === scene
        && host.snapshot?.node(target.node)?.generation == target.generation
    }
  }

  fileprivate var visibleForCancel: Bool {
    !isHiddenOrHasHiddenAncestor && !visibleRect.isEmpty
      && !sequence(first: self as NSView, next: \.superview).contains { $0.alphaValue <= 0.01 }
  }
}

extension SessionView {
  fileprivate func cancelTarget(from source: NSView) -> ExactSceneNode? {
    guard !retired, session != nil, !routeSheets.transitioning,
      let scene = snapshot, let window = macInputWindow(self),
      isWindowKey || window.isKeyWindow, source.window === window,
      !source.isHiddenOrHasHiddenAncestor
    else { return nil }
    let dialog = macModalDialog(self)
    var match: ExactSceneNode?
    for id in scene.all {
      guard let row: ExactSceneAuthored = scene.row(id, .authored),
        row.state & macEscapeAction != 0, let node = scene.node(id),
        node.flags & (SceneFlag.pressable | SceneFlag.disabled) == SceneFlag.pressable,
        scene.acceptsTarget(id, generation: node.generation)
      else { continue }
      let path = scene.path(id)
      guard dialog.map(path.contains) != false, !path.contains(where: routeRoots.hides)
      else { continue }
      if isAppToolbarChromeNode(scene, id), let bar = window.toolbar,
        bar.isVisible, bar.items.contains(where: { $0.tag == Int(id) && $0.isEnabled })
      {
        guard !scene.hiddenByAuthor(id) else { continue }
      } else {
        guard scene.isShown(path, in: self), let button = views[id],
          button.window === window, button.visibleForCancel
        else { continue }
      }
      guard match == nil else { return nil }
      match = node
    }
    return match
  }
}
