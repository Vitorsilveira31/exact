import AppKit

/// The display settings that the app reads, in the bits of the preference report.
@MainActor func macDisplayPreferences() -> UInt32 {
  let system = NSWorkspace.shared
  var bits: UInt32 = 0
  if system.accessibilityDisplayShouldReduceMotion { bits |= 1 }
  if system.accessibilityDisplayShouldReduceTransparency { bits |= 2 }
  if system.accessibilityDisplayShouldIncreaseContrast { bits |= 4 }
  if system.accessibilityDisplayShouldDifferentiateWithoutColor { bits |= 1 << 19 }
  if macShowsBorders() { bits |= 1 << 20 }
  return bits & readsDisplay
}

extension WindowSource {
  func followDisplay() {
    scheme.reading.display = macDisplayPreferences()
    // One notification covers every setting but Show Borders.
    if readsDisplay & ~(1 << 20) != 0 {
      NSWorkspace.shared.notificationCenter.addObserver(
        self, selector: #selector(displayChanged),
        name: NSWorkspace.accessibilityDisplayOptionsDidChangeNotification, object: nil)
    }
    if readsDisplay & (1 << 20) != 0 {
      scheme.borders = observeMacBorders { [weak self] in self?.displayChanged() }
    }
  }

  @objc private func displayChanged() {
    scheme.reading.display = macDisplayPreferences()
    view?.needsLayout = true
  }
}
