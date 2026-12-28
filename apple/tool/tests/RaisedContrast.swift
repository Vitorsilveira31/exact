import UIKit

/// The one system colour of the probes that link the reader.
func systemBackground(_ light: UInt32, _ dark: UInt32) -> UIColor? {
  light == 0x0102_03ff && dark == 0x0102_03ff ? .systemRed : nil
}

/// Sets the contrast of a host and returns the pair that the colour then has.
@MainActor func contrastPair(_ host: SessionView, raised: Bool) -> (UInt32, UInt32) {
  guard #available(iOS 17.0, *) else { fatalError("the probes set traits") }
  host.traitOverrides.accessibilityContrast = raised ? .high : .normal
  host.updateTraitsIfNeeded()
  var paint = ExactScenePaint()
  (paint.background_light, paint.background_dark) = (0x0102_03ff, 0x0102_03ff)
  resolveSystemBackground(host, &paint)
  precondition((paint.background_light != 0x0102_03ff) == raised)
  return (paint.background_light, paint.background_dark)
}
