import UIKit

@MainActor func colorDifferentiation(_: SessionView) -> LinkedSetting? {
  LinkedSetting(
    isOn: UIAccessibility.shouldDifferentiateWithoutColor,
    changed: UIAccessibility.differentiateWithoutColorDidChangeNotification)
}
