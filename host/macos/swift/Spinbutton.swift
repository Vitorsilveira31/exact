import AppKit

/// A spinbutton that the app draws itself. VoiceOver reads its `aria-valuetext`, or its number,
/// and changes it with the arrow keys that the app's `keydown` handles.
final class MacSpinbuttonBox: SceneBoxView {
  private var spoken: String?

  // https://www.w3.org/TR/core-aam-1.2/#role-map-spinbutton
  override func accessibilityRole() -> NSAccessibility.Role? { .incrementor }
  override func isAccessibilityElement() -> Bool { !axHidden }
  override func accessibilityValue() -> Any? { spoken }
  override func accessibilityChildren() -> [Any]? { [] }

  override func resetForRecycle(newId: UInt32) {
    super.resetForRecycle(newId: newId)
    spoken = nil
  }

  fileprivate func speak(_ text: String) {
    let next = text.isEmpty ? nil : text
    guard next != spoken else { return }
    let changed = spoken != nil
    spoken = next
    if changed { NSAccessibility.post(element: self, notification: .valueChanged) }
  }

  override func accessibilityPerformIncrement() -> Bool { step("ArrowUp") }
  override func accessibilityPerformDecrement() -> Bool { step("ArrowDown") }

  private func step(_ key: String) -> Bool {
    enclosingSessionView()?.postSpinbuttonKey(nodeId, key) ?? false
  }
}

@inline(__always) func isMacSpinbutton(_ snapshot: Snapshot, _ id: UInt32) -> Bool {
  snapshot.role(id) == .spinbutton
}

@MainActor func syncMacSpinbutton(_ box: SceneBoxView, _ snapshot: Snapshot) {
  (box as? MacSpinbuttonBox)?.speak(snapshot.text(box.nodeId))
}

extension SessionView {
  /// The key goes to the spinbutton itself, because VoiceOver can act on it without the focus.
  /// It does not join the keystrokes that wait for the engine: those go to the focused element.
  fileprivate func postSpinbuttonKey(_ id: UInt32, _ key: String) -> Bool {
    flushPendingFocusOut()
    let modalOpen = macosHasDialogs && appOpenDialogsCount(self) > 0
    guard let session, let snapshot,
      let node = keyListener(id, in: snapshot, modalOpen: modalOpen)
    else { return false }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: id, generation: node.generation)
    let value = "\(key)\n\(key)\nfalse\nfalse"
    let delivered = postAppNativeEvent(
      session, target, SceneNativeEvent.key.rawValue, value, snapshot)
    if delivered || !macCoreOffMain { take() }
    return delivered
  }
}
