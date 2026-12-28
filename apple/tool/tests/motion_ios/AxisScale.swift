import Metal
import UIKit

/// CSS Transforms 2 scales a box along its own axes, then turns it.
private func css(_ x: CGFloat, _ y: CGFloat, _ degrees: CGFloat) -> CATransform3D {
  CATransform3DMakeAffineTransform(
    CGAffineTransform(scaleX: x, y: y).concatenating(.init(rotationAngle: degrees * .pi / 180)))
}

private func same(_ a: CATransform3D, _ b: CATransform3D) -> Bool {
  zip([a.m11, a.m12, a.m21, a.m22, a.m41, a.m42], [b.m11, b.m12, b.m21, b.m22, b.m41, b.m42])
    .allSatisfy { abs($0 - $1) < 0.001 }
}

@MainActor
func checkAxisScale(
  _ session: SessionView, _ snap: Snapshot, turns: [String], reverse: [String], alternate: String,
  onward: [String], holds: [String], shrink: String, turning: String,
  flip: String,
  over: String, paused: String, even: String, shrinkExit: String, evenExit: String
) {
  let id: UInt32 = 601
  let prefix = "exact.keyframe.0."
  func mount(_ wire: String, exits: Bool = false) -> UIView {
    let view = exits ? ExitView() : UIView()
    view.frame = CGRect(x: 0, y: 0, width: 300, height: 80)
    session.addSubview(view)
    session.views[id] = view
    snap.nodes[id] = ExactSceneNode(node: id, generation: 1, width: 300, height: 80)
    snap.keyframeAnims[id] = ExactSceneKeyframeAnim(node: id, flags: exits ? 2 : 1)
    snap.keyframeWires[id] = Array(wire.utf8)
    session.syncMotionApply([id])
    return view
  }
  func unmount() {
    session.retireMotion(id)
    session.views.removeValue(forKey: id)?.removeFromSuperview()
  }
  // A process without a window has presentation layers only under a renderer.
  let target = MTLTextureDescriptor.texture2DDescriptor(
    pixelFormat: .bgra8Unorm, width: 1, height: 1, mipmapped: false)
  target.usage = .renderTarget
  guard let texture = MTLCreateSystemDefaultDevice()?.makeTexture(descriptor: target) else {
    return check(false, "no Metal device to sample animations with")
  }
  let renderer = CARenderer(mtlTexture: texture)
  func presented(_ layer: CALayer, at seconds: Double = 0.1) -> CALayer {
    let root = CALayer()
    root.speed = 0
    root.timeOffset = 1 + seconds
    let sample = CALayer()
    sample.bounds = layer.bounds
    sample.transform = layer.transform
    root.addSublayer(sample)
    renderer.layer = root
    for key in layer.animationKeys() ?? [] {
      let track = layer.animation(forKey: key)!.copy() as! CAAnimation
      track.beginTime = 1
      sample.add(track, forKey: key)
    }
    CATransaction.flush()
    guard let shown = sample.presentation() else {
      check(false, "no presentation of the scaled layer")
      return sample
    }
    return shown
  }

  let angles: [[CGFloat]] = [
    [0, 0, 40, 40, 160, 320, 0], [40, 40, 80, 80, 200, 360, 40],
    [0, 0, 45, 45, 180, 360, 0], [36, 36, 72, 72, 180, 324, 36],
  ]
  for (wire, expected) in zip(turns, angles) {
    let layer = mount(wire).layer
    for (time, angle) in zip([0.05, 0.099, 0.100, 0.101, 0.45, 0.855, 0.95], expected) {
      let shown = presented(layer, at: time).transform
      check(same(shown, css(1, 1, angle)), "at \(time)s expected \(angle) degrees, got \(shown)")
    }
    unmount()
  }

  // At a reverse jump the later interval still owns the boundary.
  for (wire, pair) in zip(reverse, [[60, 0], [120, 60], [120, 0], [80, 40]] as [[CGFloat]]) {
    let layer = mount(wire).layer
    for (time, angle) in zip([-0.05, 0, 0.001, 0.5, 0.501], [120, 120, pair[0], pair[0], pair[1]]) {
      let shown = presented(layer, at: time).transform
      check(same(shown, css(1, 1, angle)), "reverse at \(time)s expected \(angle), got \(shown)")
    }
    unmount()
  }
  let back = mount(alternate).layer
  for (time, angle) in zip(
    [0.5, 0.501, 1.0, 1.499, 1.5, 1.501], [60, 0, 0, 0, 60, 60] as [CGFloat])
  {
    check(
      same(presented(back, at: time).transform, css(1, 1, angle)), "alternate-reverse at \(time)")
  }
  unmount()
  // The second pass of `alternate` runs the same intervals backwards. The end callback
  // settles the fill before the first jump.
  let passes: [[CGFloat]] = [
    [0, 0, 0, 60, 60, 60, 60, 60, 0], [0, 60, 60, 120, 120, 120, 120, 120, 60],
    [0, 0, 0, 120, 120, 120, 120, 120, 0], [0, 40, 40, 80, 80, 80, 80, 80, 40],
  ]
  for (wire, expected) in zip(onward, passes) {
    let layer = mount(wire).layer
    let times = [-0.05, 0.001, 0.499, 0.5, 0.999, 1.001, 1.499, 1.5, 1.501]
    for (time, angle) in zip(times, expected) {
      let shown = presented(layer, at: time).transform
      check(same(shown, css(1, 1, angle)), "alternate at \(time)s expected \(angle), got \(shown)")
    }
    for key in layer.animationKeys() ?? [] {
      layer.animation(forKey: key)?.delegate?.animationDidStop?(CAAnimation(), finished: true)
    }
    check(same(layer.transform, css(1, 1, 0)), "alternate must settle at 0, got \(layer.transform)")
    unmount()
  }
  for (wire, angle) in zip(holds, [120, 60, 0, 0] as [CGFloat]) {
    let shown = mount(wire).layer.transform
    check(same(shown, css(1, 1, angle)), "paused step expected \(angle), got \(shown)")
    unmount()
  }

  let plain = presented(mount(shrink).layer).frame
  check(
    abs(plain.width - 210) < 0.01 && abs(plain.height - 62) < 0.01,
    "a 300 x 80 box shrinking to 0.4 0.55 must measure 210 x 62 halfway, got \(plain.size)")
  unmount()

  let turned = mount(turning)
  check(
    same(presented(turned.layer).transform, css(0.7, 0.775, 15)),
    "a turn in the same stops must follow the scale")
  turned.layer.animation(forKey: prefix + "transform.scale.x")?.delegate?.animationDidStop?(
    CAAnimation(), finished: true)
  check(
    same(turned.layer.transform, css(0.4, 0.55, 30)), "the finished entry must hold both factors")
  unmount()

  for (wire, x, y) in [(flip, -0.3, 0.775), (over, -0.7, -0.4)] as [(String, CGFloat, CGFloat)] {
    let shown = presented(mount(wire).layer).transform
    check(same(shown, css(x, y, 15)), "a box mirrored by \(x) \(y) shows \(shown)")
    unmount()
  }

  check(
    same(mount(paused).layer.transform, css(0.7, 0.775, 0)),
    "a paused entry must show both factors")
  unmount()

  let keys = mount(even).layer.animationKeys() ?? []
  check(keys == [prefix + "transform.scale"], "one factor must keep one track, got \(keys)")
  unmount()

  // An exit catches one factor for both axes as Core Animation shows it, depth included.
  let caught = mount(evenExit, exits: true)
  caught.layer.transform = CATransform3DMakeScale(0.7, 0.7, 0.7)
  snap.nodes.removeValue(forKey: id)
  session.prepareExitMotion(id)
  let track = session.layer.sublayers!.last!.animation(forKey: prefix + "transform.scale")
  let from = ((track as? CAKeyframeAnimation)?.values as? [CGFloat])?.first ?? 0
  check(abs(from - 0.7) < 0.001, "an exit caught at 0.7 starts at \(from)")
  unmount()

  // An exit starts at the factor each axis shows, also from a mirrored box.
  for (x, y, angle, wire, end) in [
    (0.7, 0.775, 0, shrinkExit, (0.4, 0.55)), (0.7, 0.775, 30, evenExit, (0.5, 0.5)),
    (-0.7, 0.775, 0, shrinkExit, (0.4, 0.55)), (0.7, -0.775, 10, shrinkExit, (0.4, 0.55)),
  ] as [(CGFloat, CGFloat, CGFloat, String, (CGFloat, CGFloat))] {
    let view = mount(wire, exits: true)
    view.layer.transform = css(x, y, angle)
    snap.nodes.removeValue(forKey: id)
    session.prepareExitMotion(id)
    let ghost = session.layer.sublayers!.last!
    func values(_ axis: String) -> [CGFloat] {
      let track = ghost.animation(forKey: prefix + "transform.scale." + axis)
      return ((track as? CAKeyframeAnimation)?.values as? [CGFloat]) ?? []
    }
    for (axis, from, to) in [("x", x, end.0), ("y", y, end.1)] {
      let shown = values(axis)
      check(
        shown.count == 2 && abs(shown[0] - from) < 0.001 && abs(shown[1] - to) < 0.001,
        "the exit from \(x) \(y) at \(angle) degrees plays \(axis) through \(shown)")
    }
    let middle = presented(ghost).transform
    let expected = css((x + end.0) / 2, (y + end.1) / 2, angle)
    check(
      same(middle, expected),
      "the exit from \(x) \(y) at \(angle) degrees shows \(middle) halfway, not \(expected)")
    unmount()
  }
}
