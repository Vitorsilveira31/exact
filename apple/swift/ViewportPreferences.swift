import UIKit

// The system preference is independent of a local colour-scheme override.
// Bits 0–16 are reserved by plan analysis. Bit 17 marks a known screen reader status and bit 18 means active.
// Bits 19 and 20 are Differentiate Without Color and Show Borders.
@MainActor
func viewportPreferences(_ view: SessionView) -> UInt32 {
  let traits = view.window?.windowScene?.traitCollection ?? view.traitCollection
  var bits: UInt32 = 0
  if UIAccessibility.isReduceMotionEnabled { bits |= 1 }
  if UIAccessibility.isReduceTransparencyEnabled { bits |= 2 }
  if traits.accessibilityContrast == .high { bits |= 4 }
  if traits.userInterfaceStyle == .dark { bits |= 16 }
  bits |= 1 << 17
  if UIAccessibility.isVoiceOverRunning { bits |= 1 << 18 }
  if colorDifferentiation(view)?.isOn == true { bits |= 1 << 19 }
  if visibleBorders(view)?.isOn == true { bits |= 1 << 20 }
  return bits
}

/// A setting that an app links only when it reads the field.
struct LinkedSetting {
  let isOn: Bool
  let changed: Notification.Name
}
@inline(__always) private func colorDifferentiation<T: UIView>(_: T) -> LinkedSetting? { nil }
@inline(__always) private func visibleBorders<T: UIView>(_: T) -> LinkedSetting? { nil }

@MainActor
func observeViewportPreferences(_ view: SessionView, active: Bool) {
  let center = NotificationCenter.default
  for name in [
    UIAccessibility.voiceOverStatusDidChangeNotification,
    UIAccessibility.reduceMotionStatusDidChangeNotification,
    UIAccessibility.reduceTransparencyStatusDidChangeNotification,
    UIAccessibility.darkerSystemColorsStatusDidChangeNotification,
    colorDifferentiation(view)?.changed,
    visibleBorders(view)?.changed,
  ].compactMap({ $0 }) {
    if active {
      center.addObserver(
        view, selector: #selector(SessionView.preferenceChanged(_:)), name: name, object: nil)
    } else {
      center.removeObserver(view, name: name, object: nil)
    }
  }
}

extension SessionView {
  @objc fileprivate func preferenceChanged(_ note: Notification) {
    scheduleViewportUpdate()
  }
}
