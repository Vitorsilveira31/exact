import UIKit

/// Copy each point before UIKit reuses the touch. The display link drains one batch per frame.
@MainActor struct PointerSamples {
  private var points = ""
  private var count = 0

  static func location(_ touch: UITouch, in view: UIView?) -> CGPoint {
    touch.preciseLocation(in: view)
  }

  static func history(_ event: UIEvent, _ finger: UITouch) -> [UITouch]? {
    guard let points = event.coalescedTouches(for: finger), !points.isEmpty else { return [finger] }
    return points
  }

  var full: Bool { count == 64 }

  mutating func append(_ point: CGPoint, _ touch: UITouch) {
    points += ";\(point.x),\(point.y),\(touch.timestamp * 1000)"
    count += 1
  }

  mutating func take() -> String {
    defer { self = PointerSamples() }
    return points
  }
}
