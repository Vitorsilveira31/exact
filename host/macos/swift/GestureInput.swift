/// Owns the gesture runtime of one session, for the pointer input that presents its gestures.
@MainActor class MacGestureInput: MacPointerInput {
  let raw = exact_gesture_session_create()

  override init() {
    super.init()
    NSWorkspace.shared.notificationCenter.addObserver(
      self, selector: #selector(motionChanged),
      name: NSWorkspace.accessibilityDisplayOptionsDidChangeNotification, object: nil)
    motionChanged()
  }

  @objc private func motionChanged() {
    exact_gesture_set_still(raw, NSWorkspace.shared.accessibilityDisplayShouldReduceMotion)
  }

  deinit { exact_gesture_session_free(raw) }
}
