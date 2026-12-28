import Accessibility
import UIKit

/// iOS has had Show Borders since 26.1.
@MainActor func visibleBorders(_: SessionView) -> LinkedSetting? {
  guard #available(iOS 26.1, *) else { return nil }
  return LinkedSetting(
    isOn: AccessibilitySettings.showBordersEnabled,
    changed: AccessibilitySettings.showBordersEnabledStatusDidChangeNotification)
}
