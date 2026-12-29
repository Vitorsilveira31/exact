// AppKit can defer the paint that starts the fill until after placement.
@MainActor private let fillGroupKey = unsafeBitCast(MotionGroup.self, to: UnsafeRawPointer.self)

@MainActor func bindMotionFill(_ host: SessionView, _ id: UInt32, _ fill: MacBackground) {
  guard let owner = fill.transition else { return }
  objc_setAssociatedObject(
    owner, fillGroupKey, MotionResults.of(host).group(id), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

@MainActor func watchMotionFill(_ owner: BackgroundTransition, _ animation: CAAnimation) {
  (objc_getAssociatedObject(owner, fillGroupKey) as? MotionGroup)?.watch(animation)
}

func isPoseClock(_ key: String) -> Bool { key.hasPrefix("exact.pose.") }

/// A pose combines several clocks and can be rebuilt when the box changes size. Give each
/// changed property its own stop on the same layer, independent of that combined animation.
@MainActor func watchPose(
  _ host: SessionView, _ id: UInt32, _ layer: CALayer, _ name: String, _ clock: CABasicAnimation?
) {
  let key = "exact.pose." + name
  guard let clock else { return layer.removeAnimation(forKey: key) }
  let stop = CAAnimationGroup()
  stop.animations = []
  stop.beginTime = clock.beginTime
  stop.duration = clock.duration
  watchMotion(host, id, stop)
  layer.add(stop, forKey: key)
}
