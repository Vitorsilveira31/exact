// The values of a drawing that have a transition. Core Animation plays each
// change on the layer of its shape, so a change writes one layer.
import UIKit

/// How a bound value of a shape moves to its next value, in seconds. The
/// curves have the numbers of `NativeTiming` in `motion/src/native.rs`.
public struct VectorTiming {
  public var curve: UInt8
  public var duration: CGFloat = 0
  public var delay: CGFloat = 0
  public var stiffness: CGFloat = 0
  public var damping: CGFloat = 0
  public var mass: CGFloat = 0
  public var points: [CGFloat] = [0, 0, 0, 0]
}

enum VectorMoving: UInt8 {
  case fill, stroke, outline, dashOffset

  var key: String {
    switch self {
    case .fill: "fillColor"
    case .stroke: "strokeColor"
    case .outline: "path"
    case .dashOffset: "lineDashPhase"
    }
  }
}

/// Builds the animation of one key from a timing, two values, the time of the
/// layer and the animation it replaces. The app owns the curves, which its
/// boxes use too.
public typealias VectorAnimation = (
  String, VectorTiming, Any, Any, CFTimeInterval, CABasicAnimation?
) -> CABasicAnimation

extension CGPath {
  var isFlat: Bool {
    let box = boundingBoxOfPath
    return box.width == 0 || box.height == 0
  }

  /// CSS moves the points of two outlines only when their segments agree.
  fileprivate func matches(_ other: CGPath) -> Bool {
    func segments(_ path: CGPath) -> [CGPathElementType] {
      var types: [CGPathElementType] = []
      path.applyWithBlock { types.append($0.pointee.type) }
      return types
    }
    return segments(self) == segments(other)
  }

  /// The same outline without lines. Core Animation turns the handles of a
  /// segment on its way, which bends a line. One with no handles stays straight.
  /// A record has no quadratic segments.
  fileprivate var cubic: CGPath {
    let path = CGMutablePath()
    applyWithBlock { element in
      let p = element.pointee.points
      switch element.pointee.type {
      case .moveToPoint: path.move(to: p[0])
      case .addLineToPoint:
        path.addCurve(to: p[0], control1: path.currentPoint, control2: p[0])
      case .addCurveToPoint: path.addCurve(to: p[2], control1: p[0], control2: p[1])
      default: path.closeSubpath()
      }
    }
    return path
  }
}

extension CGColor {
  fileprivate func scaled(_ factor: CGFloat) -> CGColor {
    copy(alpha: min(1, alpha * factor)) ?? self
  }
}

extension CAShapeLayer {
  /// A clip lies in the space of the layer that it covers.
  func enlarge() {
    position = CGPoint(x: position.x * dashScale, y: position.y * dashScale)
    setAffineTransform(CGAffineTransform(scaleX: dashScale, y: dashScale))
  }

  /// What a running animation shows now.
  private func shown(_ what: VectorMoving) -> CAShapeLayer? {
    animation(forKey: what.key) == nil ? nil : presentation()
  }

  /// Play the change to a value that the model already has.
  private func move(
    _ what: VectorMoving, _ timing: VectorTiming, from: Any, to: Any, by animate: VectorAnimation
  ) {
    let now = convertTime(CACurrentMediaTime(), from: nil)
    let previous = animation(forKey: what.key) as? CABasicAnimation
    let next = animate(what.key, timing, from, to, now, previous)
    if timing.duration == 0 { next.beginTime = now }
    add(next, forKey: what.key)
  }

  func paint(
    _ what: VectorMoving, _ next: CGColor?, _ timing: VectorTiming?, by animate: VectorAnimation?
  ) {
    let old = what == .fill ? fillColor : strokeColor
    guard old != next else { return }
    let live = shown(what)
    let start = live.map { what == .fill ? $0.fillColor : $0.strokeColor } ?? old
    if what == .fill { fillColor = next } else { strokeColor = next }
    // A row without its first value has no colour to start from.
    guard let timing = timing?.playing, let animate, let start, let next,
      start != next || timing.curve == 5
    else { return removeAnimation(forKey: what.key) }
    move(what, timing, from: start, to: next, by: animate)
  }

  /// Restate the values of a running change, whose clock goes on.
  private func restate(_ what: VectorMoving, _ value: (Any) -> Any) {
    guard let running = animation(forKey: what.key)?.copy() as? CABasicAnimation else { return }
    running.fromValue = running.fromValue.map(value)
    running.toValue = running.toValue.map(value)
    running.setValue(running.value(forKey: "exactStart").map(value), forKey: "exactStart")
    add(running, forKey: what.key)
  }

  /// The opacity of a stroke changes at once, under a colour that still moves.
  func fade(from old: CGFloat, to next: CGFloat) {
    guard old > 0 else { return removeAnimation(forKey: VectorMoving.stroke.key) }
    restate(.stroke) { ($0 as! CGColor).scaled(next / old) }
  }

  /// Cut dashes along a new outline, under an offset that still moves.
  func redash(_ s: VectorShape, along outline: CGPath) {
    let old = dashUnit
    dash(s, along: outline)
    if dashUnit != old { restate(.dashOffset) { ($0 as! CGFloat) * self.dashUnit / old } }
  }

  func shift(to next: CGFloat, _ timing: VectorTiming?, by animate: VectorAnimation?) {
    let start = shown(.dashOffset)?.lineDashPhase ?? lineDashPhase
    lineDashPhase = next
    guard let timing = timing?.playing, let animate, start != next || timing.curve == 5 else {
      return removeAnimation(forKey: VectorMoving.dashOffset.key)
    }
    move(.dashOffset, timing, from: start, to: next, by: animate)
  }

  /// `old` and `next` are outlines, also when they have no area and the model shows none.
  func reshape(
    from old: CGPath?, to next: CGPath?, closed: Bool, _ timing: VectorTiming?,
    by animate: VectorAnimation?
  ) {
    let wait = "hidden"
    removeAnimation(forKey: wait)
    let live = shown(.outline)?.path
    guard let timing = timing?.playing, let animate, let old, let next, old.matches(next)
    else { return removeAnimation(forKey: VectorMoving.outline.key) }
    let (start, end) = ((live ?? old).cubic, next.cubic)
    guard start != end || timing.curve == 5 else {
      return removeAnimation(forKey: VectorMoving.outline.key)
    }
    move(.outline, timing, from: start, to: end, by: animate)
    if closed && start.isFlat && timing.delay > 0 {
      // The stroke of an outline without area is a line, which the delay would show.
      let hidden = CABasicAnimation(keyPath: wait)
      (hidden.fromValue, hidden.toValue) = (true, true)
      hidden.duration = timing.delay
      add(hidden, forKey: wait)
    }
  }
}

extension VectorTiming {
  /// `nil` where a change shows at once.
  fileprivate var playing: VectorTiming? {
    duration + delay > 0 && !UIAccessibility.isReduceMotionEnabled ? self : nil
  }
}
