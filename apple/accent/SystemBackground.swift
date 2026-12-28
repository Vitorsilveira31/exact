import UIKit

/// The paint row carries the pair of a system colour at normal contrast. Under Increase Contrast
/// UIKit supplies the pair, at the base level as before. The row raster calls this from a function
/// without an actor.
func resolveSystemBackground(_ host: SessionView, _ paint: inout ExactScenePaint) {
  guard host.traitCollection.accessibilityContrast == .high,
    let colour = systemBackground(paint.background_light, paint.background_dark)
  else { return }
  func rgba(_ style: UIUserInterfaceStyle, _ pair: UInt32) -> UInt32 {
    let traits = UITraitCollection(traitsFrom: [
      host.traitCollection, UITraitCollection(userInterfaceStyle: style),
      UITraitCollection(userInterfaceLevel: .base),
    ])
    var (red, green, blue, alpha) = (CGFloat(0), CGFloat(0), CGFloat(0), CGFloat(0))
    guard
      colour.resolvedColor(with: traits).getRed(&red, green: &green, blue: &blue, alpha: &alpha)
    else { return pair }
    let byte = { (part: CGFloat) in UInt32((min(max(part, 0), 1) * 255).rounded()) }
    return byte(red) << 24 | byte(green) << 16 | byte(blue) << 8 | byte(alpha)
  }
  paint.background_light = rgba(.light, paint.background_light)
  paint.background_dark = rgba(.dark, paint.background_dark)
}
