import AppKit

/// Draws the `:active` look of the control that is held. The view stays at rest below it, so the
/// control keeps its pointer area, and a change made meanwhile is still there after the release.
@MainActor struct MacPress {
  private weak var held: SceneControlView?
  private var keyLoss: NSObjectProtocol?

  mutating func hold(_ control: SceneControlView, _ pressed: Bool, _ host: SessionView) {
    release(host)
    guard pressed else { return }
    held = control
    // A dialog or another app can take the window before the button goes up.
    keyLoss = NotificationCenter.default.addObserver(
      forName: NSWindow.didResignKeyNotification, object: control.window, queue: nil
    ) { [weak host] _ in
      MainActor.assumeIsolated { if let host { host.press.release(host) } }
    }
    Self.draw(control, true, on: host, animated: true)
  }

  private mutating func release(_ host: SessionView, animated: Bool = true) {
    if let control = letGo() { Self.draw(control, false, on: host, animated: animated) }
  }

  private mutating func letGo() -> SceneControlView? {
    if let keyLoss { NotificationCenter.default.removeObserver(keyLoss) }
    defer { (held, keyLoss) = (nil, nil) }
    return held
  }

  /// A new revision or appearance can change the look, disable the control or hide it.
  mutating func refresh(_ host: SessionView) {
    guard let held else { return }
    if held.window == nil || held.isHiddenOrHasHiddenAncestor {
      release(host, animated: false)
    } else {
      Self.draw(held, true, on: host, animated: false)
    }
  }

  /// A reused view starts without the look of the control it showed before.
  mutating func forget(_ control: SceneControlView) {
    if held === control { _ = letGo() }
    for layer in [control.layer, control.fillLayer] {
      for key in [scale, opacity, background] { layer?.removeAnimation(forKey: key) }
    }
  }

  private static func draw(
    _ control: SceneControlView, _ pressed: Bool, on host: SessionView, animated: Bool
  ) {
    guard let layer = control.layer, let snapshot = host.snapshot else { return }
    let id = control.nodeId
    var row: ExactScenePressFeedback? =
      pressed && !control.isDisabled ? snapshot.row(id, .pressfeedback) : nil
    // The row can belong to a control above that names this one as its child.
    if let up = row?.flags, up >> MotionPressFlag.upShift != 0 { row = nil }
    func value<T>(_ flag: UInt32, _ read: (ExactScenePressFeedback) -> T) -> T? {
      row.flatMap { $0.flags & flag != 0 ? read($0) : nil }
    }
    let animated = animated && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
    let rest = control.alphaValue
    let fade = value(MotionPressFlag.hasOpacity) {
      let whole = $0.flags & MotionPressFlag.opacityAbsolute != 0 ? 1 : rest
      return CGFloat($0.opacity) * whole - rest
    }
    let factor = value(MotionPressFlag.hasScale) { CGFloat($0.scale) }
    let centre = CGPoint(x: control.bounds.midX, y: control.bounds.midY)
    // An outer shadow is a sibling, so it moves and fades with the control.
    for view in [control] + appOuterShadowCarriers(host, id) {
      guard let layer = view.layer else { continue }
      add(fade ?? 0, rest: 0, "opacity", opacity, on: layer, animated) { $0 }
      let point = view.convert(centre, from: control)
      add(factor ?? 1, rest: 1, "transform", scale, on: layer, animated) {
        NSValue(caTransform3D: scaled(layer, by: $0, around: point))
      }
    }
    let ground = value(MotionPressFlag.hasBg) {
      packedCGColor(macViewIsDark(control) ? $0.bg_dark : $0.bg_light)
    }
    let fill = control.fillLayer ?? layer
    let path = fill is CAShapeLayer ? "fillColor" : "backgroundColor"
    show(ground, path, background, on: fill, animated)
    // A revision can give the control a fill layer of its own while it is held.
    if fill !== layer { layer.removeAnimation(forKey: background) }
  }

  /// Adds `end` to whatever the layer shows, so that a transition or an animation goes on below
  /// the press. `rest` changes nothing.
  private static func add(
    _ end: CGFloat, rest: CGFloat, _ path: String, _ key: String, on layer: CALayer,
    _ animated: Bool, _ value: (CGFloat) -> Any
  ) {
    let running = layer.animation(forKey: key) as? CABasicAnimation
    guard end != rest || running != nil else { return }
    guard end != rest || animated else { return layer.removeAnimation(forKey: key) }
    var (from, time) = (animated ? rest : end, duration)
    if let running, let first = running.value(forKey: "exactFrom") as? CGFloat,
      let last = running.value(forKey: "exactTo") as? CGFloat
    {
      let left = remaining(running, layer)
      let now = first + (last - first) * eased(1 - left / running.duration)
      if last == end {
        (from, time) = (now, left)
      } else if animated {
        from = now
      }
    }
    let animation = CABasicAnimation(keyPath: path)
    (animation.fromValue, animation.toValue) = (value(from), value(end))
    animation.setValue(from, forKey: "exactFrom")
    animation.setValue(end, forKey: "exactTo")
    animation.isAdditive = true
    install(animation, key, on: layer, held: end != rest, for: time)
  }

  private static func remaining(_ running: CABasicAnimation, _ layer: CALayer) -> Double {
    let now = layer.convertTime(CACurrentMediaTime(), from: nil)
    return min(max(0, running.beginTime + running.duration - now), running.duration)
  }

  /// Core Animation applies animations in the order in which they begin. Each revision begins
  /// the rest of the press again, so that it stays above what the revision has started.
  private static func install(
    _ animation: CABasicAnimation, _ key: String, on layer: CALayer, held: Bool, for time: Double
  ) {
    animation.beginTime = layer.convertTime(CACurrentMediaTime(), from: nil)
    // Core Animation takes 0 for its default duration.
    animation.duration = max(time, 0.001)
    animation.timingFunction = CAMediaTimingFunction(name: .easeOut)
    animation.fillMode = held ? .both : .backwards
    animation.isRemovedOnCompletion = !held
    layer.add(animation, forKey: key)
  }

  /// The way that `CAMediaTimingFunction(name: .easeOut)`, a curve with the points (0, 0) and
  /// (0.58, 1), has gone after a part of its time.
  private static func eased(_ time: Double) -> CGFloat {
    var (low, high) = (0.0, 1.0)
    for _ in 0..<20 {
      let middle = (low + high) / 2
      if middle * middle * (1.74 - 0.74 * middle) < time { low = middle } else { high = middle }
    }
    return CGFloat(low * low * (3 - 2 * low))
  }

  /// Holds a colour over the layer's own, or without one lets go of it.
  private static func show(
    _ target: CGColor?, _ path: String, _ key: String, on layer: CALayer, _ animated: Bool
  ) {
    let running = layer.animation(forKey: key) as? CABasicAnimation
    guard target != nil || running != nil else { return }
    guard target != nil || animated else { return layer.removeAnimation(forKey: key) }
    var (moves, time) = (animated, duration)
    if let running, let target, CFEqual(running.toValue as AnyObject, target) {
      time = remaining(running, layer)
      moves = time > 0
    }
    let animation = CABasicAnimation(keyPath: path)
    animation.toValue = target ?? layer.value(forKeyPath: path)
    animation.fromValue =
      moves ? (layer.presentation() ?? layer).value(forKeyPath: path) : animation.toValue
    install(animation, key, on: layer, held: target != nil, for: time)
  }

  /// Scales a layer around a point of its bounds. The window server applies an additive
  /// transform after the layer's own, so the centre is where that one puts the point.
  private static func scaled(_ layer: CALayer, by factor: CGFloat, around point: CGPoint)
    -> CATransform3D
  {
    let x = point.x - layer.bounds.minX - layer.bounds.width * layer.anchorPoint.x
    let y = point.y - layer.bounds.minY - layer.bounds.height * layer.anchorPoint.y
    let centre = CGPoint(x: x, y: y).applying(layer.affineTransform())
    var pose = CATransform3DMakeTranslation(centre.x, centre.y, 0)
    pose = CATransform3DScale(pose, factor, factor, 1)
    return CATransform3DTranslate(pose, -centre.x, -centre.y, 0)
  }
}

private let duration = 0.12
private let scale = "exact.press.transform"
private let opacity = "exact.press.opacity"
private let background = "exact.press.background"
