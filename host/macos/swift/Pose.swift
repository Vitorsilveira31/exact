import AppKit

/// Turns a box about its centre, together with its scale and its size.
///
/// AppKit places the model at its destination and turns it about the origin of its frame. Each
/// keyframe holds the whole pose, so its order is the same in the window and offscreen: the scale,
/// then the turn (https://www.w3.org/TR/css-transforms-2/#ctm). A translation adds to it.
@MainActor enum MacPose {
  static let key = "exact.rotate"
  private static let turn = "exactTurn", width = "exactScaleX", height = "exactScaleY"
  private static let share = "exactTranslate", start = "exactStart"

  static func play(
    _ layer: CALayer, from old: ExactSceneTransform, to row: ExactSceneTransform,
    _ now: CFTimeInterval, resizes: Bool, still: Bool = false,
    observe: (String, CABasicAnimation?) -> Void = { _, _ in }
  ) {
    let running = layer.animation(forKey: key)
    var clocks: [String: CABasicAnimation] = [:]
    var changed = false
    // Every clock runs a difference to zero and starts with what the last one had left.
    func run(
      _ name: String, _ change: CGFloat, _ timing: ExactSceneTransitionTiming, restart: Bool
    ) {
      let last = running?.value(forKey: name) as? CABasicAnimation
      guard !timing.disabled, timing.duration + timing.delay > 0 else {
        if last != nil { observe(name, nil) }
        changed = changed || last != nil
        return
      }
      guard restart else {
        clocks[name] = last
        return
      }
      changed = true
      if still { return observe(name, nil) }
      let from = change + (last.map { left($0, at: now) } ?? 0)
      guard from != 0 else { return observe(name, nil) }
      let clock = timing.animation("transform", from: from, to: 0, now: now)
      if timing.duration == 0 { clock.beginTime = now }
      clocks[name] = clock
      observe(name, clock)
    }
    func degrees(_ pose: ExactSceneTransform) -> CGFloat {
      CGFloat(pose.axis_z < 0 ? -pose.angle : pose.angle)
    }
    let angle = degrees(old) - degrees(row)
    run(turn, angle, row.rotate_timing, restart: angle != 0)
    if row.transitions & 1 != 0 {
      // Both factors are one property. A change of either starts both again.
      let (from, to) = (old.factors, row.factors)
      run(width, from.x - to.x, row.scale_timing, restart: from != to)
      run(height, from.y - to.y, row.scale_timing, restart: from != to)
    }
    guard changed || resizes else { return }
    let sizes = resizes ? ["width", "height"].compactMap { size(layer, $0) } : []
    let still = clocks.isEmpty && (sizes.isEmpty || layer.affineTransform().isIdentity)
    let end = (Array(clocks.values) + sizes).map { $0.beginTime + $0.duration }.max() ?? now
    guard !still, end > now else { return layer.removeAnimation(forKey: key) }
    let track = CAKeyframeAnimation(keyPath: "transform")
    track.beginTime = now
    track.duration = end - now
    track.fillMode = .backwards
    track.setValue(now, forKey: start)
    for (name, clock) in clocks { track.setValue(clock, forKey: name) }
    let part = CGPoint(x: CGFloat(row.tx_pct) * 0.01, y: CGFloat(row.ty_pct) * 0.01)
    track.setValue(NSValue(point: part), forKey: share)
    install(track, on: layer)
  }

  /// The poses belong to the size and scale they were made for. A box that changes during its turn
  /// takes new poses on the clocks already running.
  static func recentre(_ view: NSView) {
    guard let layer = view.layer,
      let track = layer.animation(forKey: key)?.copy() as? CAKeyframeAnimation
    else { return }
    install(track, on: layer)
  }

  /// What is left of a difference that runs to zero. A spring can pass zero.
  nonisolated static func left(_ clock: CABasicAnimation, at time: CFTimeInterval) -> CGFloat {
    let from = clock.fromValue as? CGFloat ?? 0
    let to = clock.toValue as? CGFloat ?? 0
    // A delayed step holds the old value to its end, where the last keyframe reads it.
    guard from != to else { return time <= clock.beginTime + clock.duration + 1e-6 ? from : 0 }
    return (from - to) * (1 - progress(clock, at: time))
  }

  private nonisolated static func progress(_ clock: CABasicAnimation, at time: CFTimeInterval)
    -> Double
  {
    guard let spring = clock as? CASpringAnimation else { return clock.progress(at: time) }
    let t = time - spring.beginTime
    guard t > 0, t < spring.duration else { return t > 0 ? 1 : 0 }
    // Core Animation damps a stiffer spring critically (CASpringAnimation.allowsOverdamping).
    let natural = (spring.stiffness / spring.mass).squareRoot()
    let decay = min(spring.damping / (2 * spring.mass), natural)
    let wave = (natural * natural - decay * decay).squareRoot()
    return 1 - exp(-decay * t) * (cos(wave * t) + decay * (wave > 0 ? sin(wave * t) / wave : t))
  }

  private static func size(_ layer: CALayer, _ side: String) -> CABasicAnimation? {
    layer.animation(forKey: "exact.layout.bounds.size." + side) as? CABasicAnimation
  }

  private static func install(_ track: CAKeyframeAnimation, on layer: CALayer) {
    let clock = { track.value(forKey: $0) as? CABasicAnimation }
    let (turning, x, y) = (clock(turn), clock(width), clock(height))
    let sides = (size(layer, "width"), size(layer, "height"))
    let part = (track.value(forKey: share) as? NSValue)?.pointValue ?? .zero
    let rest = layer.affineTransform()
    let factors = CGPoint(x: hypot(rest.a, rest.b), y: hypot(rest.c, rest.d))
    let angle = atan2(rest.b, rest.a)
    let full = layer.bounds.size
    // Keep the work bounded even when the angle comes from an expression.
    let end = track.beginTime + track.duration
    let start = track.value(forKey: start) as? Double ?? track.beginTime
    let whole = turning.map { abs(left($0, at: start)) } ?? 0
    let steps = ceil(min(720, max(whole / 7.5, (end - start) * 120, 1)))
    let values = (0...Int(steps)).map { i -> NSValue in
      let time = start + (end - start) * Double(i) / steps
      func more(_ clock: CABasicAnimation?) -> CGFloat { clock.map { left($0, at: time) } ?? 0 }
      let grown = CGSize(width: more(sides.0), height: more(sides.1))
      let half = CGPoint(x: (full.width + grown.width) / 2, y: (full.height + grown.height) / 2)
      let centre = CGPoint(x: full.width / 2, y: full.height / 2).applying(rest)
      let matrix = CGAffineTransform(translationX: -half.x, y: -half.y)
        .concatenating(.init(scaleX: factors.x + more(x), y: factors.y + more(y)))
        .concatenating(.init(rotationAngle: angle + more(turning) * .pi / 180))
        .concatenating(
          .init(
            translationX: centre.x + grown.width * (0.5 + part.x),
            y: centre.y + grown.height * (0.5 + part.y)))
      return NSValue(caTransform3D: CATransform3DMakeAffineTransform(matrix))
    }
    // Core Animation applies animations in the order in which they begin. The pose replaces the
    // transform, so it begins before everything that adds to it and holds its first value.
    let others = (layer.animationKeys() ?? []).compactMap {
      layer.animation(forKey: $0) as? CAPropertyAnimation
    }.filter { $0.isAdditive && $0.beginTime > 0 && $0.keyPath?.hasPrefix("transform") == true }
    track.beginTime = min(start, others.map(\.beginTime).min() ?? start) - 0.001
    track.duration = end - track.beginTime
    let lead = (start - track.beginTime) / track.duration
    track.values = [values[0]] + values
    track.keyTimes =
      [0] + (0...Int(steps)).map { NSNumber(value: lead + (1 - lead) * Double($0) / steps) }
    layer.add(track, forKey: key)
  }
}
