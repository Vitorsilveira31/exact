// Linked for a button whose `aria-keyshortcuts` names a button of a game controller.
extension ScreenController {
  fileprivate func keepPads(_ pads: PadKeys) {
    let key = unsafeBitCast(PadKeys.self, to: UnsafeRawPointer.self)
    objc_setAssociatedObject(self, key, pads, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  fileprivate func padTarget(_ name: String) -> (SessionView, Snapshot, ExactSceneNode)? {
    guard hasActiveShortcutWindow, let host = soleSession, !typesText, showsOwnPage(host),
      let scene = host.snapshot
    else { return nil }
    let named = scene.all.compactMap { scene.node($0) }.filter { node in
      Shortcut.words(scene, node.node).contains { $0 == name }
        && takesShortcut(scene, node.node, generation: node.generation)
    }
    guard
      let node = named.min(by: {
        (scene.place($0.node) ?? .max) < (scene.place($1.node) ?? .max)
      })
    else { return nil }
    return (host, scene, node)
  }

  // A focused canvas and a text selection take text input too, but they are the app's own views
  // and edit nothing. In a web page the view is WebKit's.
  private var typesText: Bool {
    guard let editor = shortcutWindow?.focusedView as? UITextInput else { return false }
    if let text = editor as? UITextView { return text.isEditable }
    return editor is UITextField || Bundle(for: type(of: editor)) != .main
  }

  // A share sheet or another system screen covers the page's buttons.
  private func showsOwnPage(_ host: SessionView) -> Bool {
    guard let root = shortcutWindow?.rootViewController else { return false }
    let shown = sequence(first: root) { $0.presentedViewController }
    guard let top = shown.prefix(while: { !$0.isBeingDismissed }).last(where: { $0 !== root })
    else { return true }
    #if NAVIGATION
      if host.modals.group(of: top) != nil { return true }
    #endif
    #if ALERTS
      if host.dialogues.presents(top) { return true }
    #endif
    return false
  }
}

extension UIView {
  // A container can say that it has the focus of the view inside it.
  fileprivate var focusedView: UIView? {
    subviews.lazy.compactMap(\.focusedView).first ?? (isFirstResponder ? self : nil)
  }
}
