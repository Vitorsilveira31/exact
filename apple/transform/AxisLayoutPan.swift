import UIKit

extension LayoutPan {
  func scrollDirection(_ fallback: CGPoint) -> CGPoint {
    travel(to: location(in: nil)) ?? fallback
  }

  override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent) {
    // Yield before UIKit can begin the pan and hold up the scroll view.
    if state == .possible, let touch = touches.first,
      let delta = travel(to: touch.location(in: nil)),
      max(abs(delta.x), abs(delta.y)) >= 4, !super.accepts(delta)
    {
      state = .failed
      return
    }
    super.touchesMoved(touches, with: event)
  }
}
