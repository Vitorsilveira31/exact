import AppKit

extension SessionView {
  /// `keydown` and `keyup` name a modifier key as on the web. A world and AppKit hear it too.
  func hearModifier(_ event: NSEvent) {
    guard let down = macModifierIsDown(event) else { return }
    if shortcutInput.hold(event, self) { return }
    if !down, heldKeys.releaseModifier(event, self) { return }
    guard let sender = event.window ?? window,
      sender === window ? isWindowKey : macHearsKeys(self, sender)
    else { return }
    flushPendingFocusOut()
    guard let session, let snapshot,
      case (let node, let hearsPress)? = keyListener(
        in: snapshot, modalOpen: macosHasDialogs && appOpenDialogsCount(self) > 0)
    else { return }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: node.node, generation: node.generation)
    // Caps Lock comes up when a person turns it off, also after the app lost the focus.
    if down, event.keyCode != 57 { heldKeys.press(event, target, self) }
    guard hearsPress || !down else { return }
    let editor = sender.firstResponder as? NSTextView
    let value = macKeyboardPayload(
      macKeyFocus, target.node, event, composing: editor?.hasMarkedText() == true, up: !down)
    if postAppNativeEvent(session, target, 6, value, snapshot) || !macCoreOffMain { take() }
  }
}
