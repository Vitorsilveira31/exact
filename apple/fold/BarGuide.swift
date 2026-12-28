import UIKit

/// Where UIKit places a bar in `view`, as insets of `view`: at the side of the system's vertical
/// bars if it has one, else at the bottom.
@MainActor func barGuideInsets(_ view: UIView) -> ExactSafeAreaInsets? {
  guard #available(iOS 27.2, *) else { return nil }
  let edge: NSDirectionalRectEdge =
    switch view.traitCollection.verticalBarEdge {
    case .leading: .leading
    case .trailing: .trailing
    default: .bottom
    }
  let insets = view.edgeInsets(for: .bar(onEdge: edge))
  return ExactSafeAreaInsets(
    top: Float(max(0, insets.top)), right: Float(max(0, insets.right)),
    bottom: Float(max(0, insets.bottom)), left: Float(max(0, insets.left)))
}
