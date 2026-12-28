import UIKit

/// The other scheme's label colour, when the bar's own has a contrast under 3:1.
@MainActor func barInk(_ ground: UIColor, _ traits: UITraitCollection) -> UIColor? {
  let (under, label) = (barLuminance(ground, traits), barLuminance(.label, traits))
  guard (max(under, label) + 0.05) / (min(under, label) + 0.05) < 3 else { return nil }
  return .label.resolvedColor(
    with: UITraitCollection(userInterfaceStyle: label > 0.5 ? .light : .dark))
}

@MainActor func barLuminance(_ color: UIColor, _ traits: UITraitCollection) -> CGFloat {
  var (r, g, b): (CGFloat, CGFloat, CGFloat) = (0, 0, 0)
  color.resolvedColor(with: traits).getRed(&r, green: &g, blue: &b, alpha: nil)
  let linear = [r, g, b].map { value in
    let c = min(max(value, 0), 1)
    return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4)
  }
  return 0.2126 * linear[0] + 0.7152 * linear[1] + 0.0722 * linear[2]
}
