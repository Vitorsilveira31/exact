import UIKit

// A screen or sheet is larger than its page: behind the bar, in the bottom safe
// area, and for a moment below a sheet's page as it springs back to a stop.
// Continue a solid surface through the rest without changing the measured height.

/// The fill of a page that covers its area, which leaves out the side safe areas in landscape.
@MainActor
func pageGround(
  _ frame: CGRect, _ layer: CALayer?, _ traits: UITraitCollection, in area: CGRect
) -> UIColor? {
  guard frame.insetBy(dx: -0.5, dy: -0.5).contains(area),
    let layer, !layer.isHidden, layer.opacity == 1, layer.mask == nil, layer.cornerRadius == 0
  else { return nil }
  return opaqueGroundColor(of: layer, in: traits)
}

@MainActor
func applyPageGround(_ content: UIView, _ fill: UIColor?, base: UIColor = .systemBackground) {
  var ground = base
  if let fill {
    ground = fill
  } else if content.backgroundColor == .clear {
    // Preserve the sheet’s native material when the route
    // stops short of the trailing safe area.
    return
  }
  if content.backgroundColor != ground { content.backgroundColor = ground }
}

@MainActor
func applyFitSheetGround(
  _ content: UIView, _ frame: CGRect, _ layer: CALayer?, traits: UITraitCollection? = nil,
  width: CGFloat? = nil, base: UIColor = .systemBackground
) {
  let area = CGRect(x: 0, y: 0, width: width ?? content.bounds.width, height: 0)
  let fill = pageGround(frame, layer, traits ?? content.traitCollection, in: area)
  applyPageGround(content, fill, base: base)
}
