// Linked for a button whose `aria-keyshortcuts` names a button of a game controller.

/// A private-use character stands for each button, so what holds for a letter key holds for it:
/// a text field, a web page and a closed popover keep it from the page's buttons.
func macPadKey(_ name: Substring) -> String? {
  PadKeys.names.firstIndex { $0.lowercased() == name }
    .flatMap { UnicodeScalar(0xE000 + $0) }.map(String.init)
}

extension MacKeyChord {
  // A menu has no sign for a controller's button.
  var showsInMenu: Bool { !(key.first.map { "\u{E000}"..."\u{E00F}" ~= $0 } ?? false) }
}

@MainActor func hearPads(_ menus: MacMenuHost) {
  let pads = PadKeys(inactive: NSApplication.didResignActiveNotification, belongs: { _ in true }) {
    [weak menus] name in
    guard let menus, let host = menus.host, let chord = MacKeyChord.parse(name),
      host.isWindowKey || macInputWindow(host)?.isKeyWindow == true
    else { return nil }
    var release: PadKeys.Release?
    _ = menus.dispatchShortcut(chord) { node in
      guard node.flags & (SceneFlag.fieldKey | SceneFlag.keyCapture) != 0 else { return false }
      release = PadKeys.hold(name, host, node)
      return true
    }
    return release
  }
  let key = unsafeBitCast(PadKeys.self, to: UnsafeRawPointer.self)
  objc_setAssociatedObject(menus, key, pads, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

extension SessionView {
  fileprivate func sendPadKey(_ id: UInt32, _ value: String) -> Bool {
    guard let session, let snapshot, let node = snapshot.node(id) else { return false }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: id, generation: node.generation)
    let delivered = postAppNativeEvent(session, target, 6, value, snapshot)
    if delivered || !macCoreOffMain { take() }
    return delivered
  }
}
