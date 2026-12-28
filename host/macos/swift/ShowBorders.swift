import Accessibility

/// Whether the person asked for visible borders. macOS has had this setting since 26.1.
func macShowsBorders() -> Bool {
  guard #available(macOS 26.1, *) else { return false }
  return AccessibilitySettings.showBordersEnabled
}

/// Calls `changed` after a change of Show Borders while the result is alive.
func observeMacBorders(_ changed: @escaping @MainActor () -> Void) -> NSObject? {
  guard #available(macOS 26.1, *) else { return nil }
  return MacBorderObserver(changed)
}

@available(macOS 26.1, *)
private final class MacBorderObserver: NSObject {
  private let changed: @MainActor () -> Void

  init(_ changed: @escaping @MainActor () -> Void) {
    self.changed = changed
    super.init()
    NotificationCenter.default.addObserver(
      self, selector: #selector(settingChanged),
      name: AccessibilitySettings.showBordersEnabledStatusDidChangeNotification, object: nil)
  }

  // The system does not say which thread posts this.
  @objc private func settingChanged() {
    Task { @MainActor [changed] in changed() }
  }
}
