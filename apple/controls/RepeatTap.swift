import UIKit

/// UIKit sends no change for a tap on the selected segment. This control sends one, so that the
/// segment's button hears each press. A finger that leaves the segment makes no press.
class RepeatTapSegments: UISegmentedControl {
  private var held: Int?

  override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) {
    held = touches.first.flatMap(segment).flatMap { $0 == selectedSegmentIndex ? $0 : nil }
    super.touchesBegan(touches, with: event)
  }

  override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) {
    if touches.first.flatMap(segment) != held { held = nil }
    super.touchesMoved(touches, with: event)
  }

  override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) {
    let index = touches.first.flatMap(segment)
    let repeated =
      index != nil && index == held && index == selectedSegmentIndex
      && isEnabledForSegment(at: selectedSegmentIndex)
    held = nil
    super.touchesEnded(touches, with: event)
    if repeated { sendActions(for: .valueChanged) }
  }

  override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) {
    held = nil
    super.touchesCancelled(touches, with: event)
  }

  private func segment(_ touch: UITouch) -> Int? {
    let point = touch.location(in: self)
    guard bounds.contains(point) else { return nil }
    let widths = (0..<numberOfSegments).map(widthForSegment)
    // UIKit shares the rest between the segments without a width of their own.
    let free = widths.filter { $0 == 0 }.count
    let share = free == 0 ? 0 : (bounds.width - widths.reduce(0, +)) / CGFloat(free)
    var x = effectiveUserInterfaceLayoutDirection == .rightToLeft ? bounds.maxX - point.x : point.x
    let index = widths.firstIndex {
      x -= $0 == 0 ? share : $0
      return x < 0
    }
    // Rounding can leave the far edge outside every width.
    return index ?? widths.indices.last
  }
}
