// The changes in a drawing play on the curves of the boxes around it.
import QuartzCore

#if canImport(ExactVectors)
  import ExactVectors
#endif

extension ExactSceneTransitionTiming {
  init(_ timing: VectorTiming) {
    self.init()
    curve = UInt32(timing.curve)
    (duration, delay) = (Float(timing.duration), Float(timing.delay))
    (stiffness, damping, mass) = (
      Float(timing.stiffness), Float(timing.damping), Float(timing.mass)
    )
    (x1, y1, x2, y2) = (
      Float(timing.points[0]), Float(timing.points[1]), Float(timing.points[2]),
      Float(timing.points[3])
    )
  }

  /// The `VectorAnimation` of a drawing.
  static func animation(
    _ key: String, _ timing: VectorTiming, _ from: Any, _ to: Any, _ now: CFTimeInterval,
    _ previous: CABasicAnimation?
  ) -> CABasicAnimation {
    Self(timing).animation(key, from: from, to: to, now: now, replacing: previous)
  }
}
