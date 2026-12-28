import UIKit

@MainActor func joinsFieldResize(_ host: SessionView) -> Bool { host.joinsLayout }

// UIKit lists pending resizes in insertion order. Once they start, use their start times.
@MainActor func resizeAnimation(
  _: SessionView, _ layer: CALayer, matching matches: (CABasicAnimation) -> Bool
) -> CABasicAnimation? {
  var newest: CABasicAnimation?
  for key in layer.animationKeys() ?? [] {
    guard let move = layer.animation(forKey: key) as? CABasicAnimation, matches(move) else {
      continue
    }
    if let earlier = newest, move.beginTime != 0,
      earlier.beginTime == 0 || earlier.beginTime > move.beginTime
    {
      continue
    }
    newest = move
  }
  return newest
}
