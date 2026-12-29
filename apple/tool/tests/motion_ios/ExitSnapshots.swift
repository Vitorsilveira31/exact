import UIKit

// Stand in for a frame already presented, even when the probe has no display server.
final class PresentedLayer: CALayer {
  var displayed = true
  override func presentation() -> Self? { displayed ? self : nil }
}

final class ExitView: UIView {
  override class var layerClass: AnyClass { PresentedLayer.self }
  var complete = true
  var captures = 0

  override func drawHierarchy(in rect: CGRect, afterScreenUpdates updates: Bool) -> Bool {
    check(!updates && rect == bounds, "exit must use the last displayed frame")
    captures += 1
    UIColor.green.withAlphaComponent(0.5).setFill()
    UIRectFillUsingBlendMode(rect, .normal)
    return complete
  }
}

@MainActor
func checkExitSnapshots(
  _ session: SessionView, _ snap: Snapshot, _ exitWire: String, _ exitBgWire: String
) {
  let phone = CGSize(width: 420, height: 912)
  for size in [phone, CGSize(width: phone.height, height: phone.width)] {
    let scale = MotionHost.exitScale(size, in: size, displayScale: 3)
    check(scale == 3, "a 1260 by 2736 exit must keep native text in either orientation")
  }
  let card = CGSize(width: 300, height: 160)
  check(MotionHost.exitScale(card, in: phone, displayScale: 3) == 3, "small exit scale")
  let giant = CGSize(width: 390, height: 10000)
  let square = CGSize(width: 1024, height: 1024)
  let strip = CGSize(width: 1, height: 2000)
  let overflow = CGSize(width: 320, height: 1000)
  for (size, window) in [(giant, phone), (square, square), (strip, strip), (overflow, phone)] {
    let scale = MotionHost.exitScale(size, in: window, displayScale: 3)
    check(scale == 2048 / max(size.width, size.height), "oversized exit escaped the edge limit")
  }

  // A failed capture may have drawn partial pixels. Repaint the backing only once.
  var modes = ["shown", "partial", "alpha", "fill", "plain", "new"]
  if #available(iOS 26.0, *) {
    modes += ["edge", "edgeTop", "edgePartial", "edgeHard", "edgeSoft", "hidden", "automatic"]
  }
  for (index, mode) in modes.enumerated() {
    let edge = mode.hasPrefix("edge")
    let scroller = edge || mode == "hidden" || mode == "automatic"
    let id = UInt32(index + 401)
    let scrollID = id + 100
    let wire = mode == "fill" ? exitBgWire : exitWire
    let view = ExitView(frame: CGRect(x: 0, y: 0, width: 16, height: 16))
    (view.layer as! PresentedLayer).displayed = mode != "new"
    view.complete = mode != "partial" && mode != "edgePartial"
    view.alpha = mode == "alpha" ? 0.5 : 1
    if mode != "fill" { view.backgroundColor = UIColor.red.withAlphaComponent(0.25) }
    let child = UIView(frame: view.bounds)
    view.addSubview(child)
    let shade = CALayer()
    shade.frame = child.bounds
    shade.shadowOpacity = mode == "plain" || scroller ? 0 : 1
    child.layer.addSublayer(shade)
    if #available(iOS 26.0, *), scroller {
      child.frame.size.height = 2
      let scroll = UIScrollView(frame: CGRect(x: 0, y: 0, width: 16, height: 6))
      scroll.contentInsetAdjustmentBehavior = .never
      scroll.contentSize = CGSize(width: 16, height: 32)
      scroll.contentOffset.y = mode == "edgeTop" ? 0 : 12
      view.insertSubview(scroll, belowSubview: child)
      switch mode {
      case "edgeSoft": snap.edges[scrollID] = ExactSceneScrollEdge(soft: 4)
      case "edgeHard": snap.edges[scrollID] = ExactSceneScrollEdge(hard: 1)
      case "hidden": snap.edges[scrollID] = ExactSceneScrollEdge(hard: 1, hidden: 1)
      case "automatic": break
      default:
        // The title owns the interaction. Its sibling scrolls beneath it.
        scroll.topEdgeEffect.isHidden = mode == "edgeTop"
        let interaction = UIScrollEdgeElementContainerInteraction()
        interaction.scrollView = scroll
        interaction.edge = .top
        child.addInteraction(interaction)
      }
      session.views[scrollID] = scroll
      ScrollEdgeHost.sync(scrollID, on: session)
    }
    let paint = CALayer()
    paint.frame = view.frame
    paint.backgroundColor = UIColor.blue.withAlphaComponent(0.5).cgColor
    session.layer.addSublayer(paint)
    session.addSubview(view)
    session.views[id] = view
    session.layers[id] = paint
    snap.nodes[id] = ExactSceneNode(node: id, generation: 1, width: 16, height: 16)
    snap.keyframeAnims[id] = ExactSceneKeyframeAnim(node: id, flags: 2)
    snap.keyframeWires[id] = Array(wire.utf8)
    session.syncMotionApply([id])
    snap.nodes.removeValue(forKey: id)
    session.prepareExitMotion(id)
    let captures = mode == "shown" || mode == "partial" || edge ? 1 : 0
    check(view.captures == captures, "unexpected displayed capture count for \(mode)")
    let ghost = session.layer.sublayers!.last!
    let pixel = centerPixelRGBA(ghost.contents as! CGImage)
    if mode == "fill" {
      check(pixel.3 == 0 && ghost.backgroundColor != nil, "animated fill baked into exit")
    } else if captures == 1 && view.complete {
      check(
        pixel.1 > 100 && pixel.2 > 40 && (185...198).contains(pixel.3),
        "displayed pixels must composite over paint, got \(pixel)")
    } else {
      check(
        pixel.0 > 45 && pixel.1 < 10 && pixel.2 > 75 && (154...166).contains(pixel.3),
        "fallback must paint the view and its backing exactly once, got \(pixel)")
    }
    session.retireMotion(id)
    if scroller {
      ScrollEdgeHost.detach(from: session)
      snap.edges[scrollID] = nil
      session.views[scrollID] = nil
    }
  }
  checkReleasedTap(session, exitWire)
}

@MainActor
private func checkReleasedTap(_ parent: SessionView, _ wire: String) {
  final class Button: UIControl {
    override class var layerClass: AnyClass { PresentedLayer.self }
  }
  let modes = [
    "tap", "held", "quick", "cancel", "tapThenCancel", "cancelThenTap",
    "translucent", "offset", "covered", "moving", "rebound",
  ]
  for mode in modes {
    let session = SessionView(frame: parent.bounds)
    let snap = Snapshot()
    session.snapshot = snap
    parent.addSubview(session)
    defer {
      MotionHost.detach(from: session)
      session.removeFromSuperview()
    }
    let (root, id): (UInt32, UInt32) = (1, 2)
    let view = ExitView(frame: CGRect(x: 0, y: 0, width: 56, height: 32))
    let shade = CALayer()
    shade.shadowOpacity = 1
    view.layer.addSublayer(shade)
    let row = UIView(frame: view.bounds.insetBy(dx: 8, dy: 8))
    view.addSubview(row)
    let button = Button(frame: row.bounds)
    button.tag = Int(id)
    let paint = CALayer()
    paint.frame = button.frame
    paint.backgroundColor = UIColor.red.withAlphaComponent(mode == "translucent" ? 0.5 : 1).cgColor
    paint.cornerRadius = 8
    row.layer.addSublayer(paint)
    row.addSubview(button)
    let ink = CALayer()
    ink.frame = button.bounds.insetBy(dx: 12, dy: 4)
    ink.backgroundColor = UIColor.white.cgColor
    button.layer.addSublayer(ink)
    session.addSubview(view)
    session.views[root] = view
    session.views[id] = button
    session.layers[id] = paint
    snap.nodes[root] = ExactSceneNode(node: root, generation: 1, width: 56, height: 32)
    snap.nodes[id] = ExactSceneNode(node: id, generation: 1, width: 40, height: 16)
    snap.parents[id] = Int64(root)
    snap.keyframeAnims[root] = ExactSceneKeyframeAnim(node: root, flags: 2)
    snap.keyframeWires[root] = Array(wire.utf8)
    snap.pressFeedback[id] = ExactScenePressFeedback(
      node: id, opacity: 1, scale: 0.95, bg_light: 0, bg_dark: 0, flags: MotionPressFlag.hasScale)
    session.syncMotionApply([root, id])
    triggerEvent(button, .touchDown)
    if mode != "quick" { MotionHost.attached(to: session)?.pressStates[id]?.downAt = 0 }
    if mode == "cancelThenTap" { triggerEvent(button, .touchCancel) }
    if mode != "held" {
      triggerEvent(button, mode == "cancel" ? .touchCancel : .touchUpInside)
    }
    if mode == "tapThenCancel" { triggerEvent(button, .touchCancel) }
    if mode == "covered" { view.addSubview(UIView(frame: row.frame)) }
    if mode == "offset" { paint.position.x += 2 }
    if mode == "moving" { row.layer.add(CABasicAnimation(keyPath: "position"), forKey: "move") }
    if mode == "rebound" { session.views[id] = UIControl(frame: button.frame) }
    snap.nodes[root] = nil
    snap.nodes[id] = nil
    session.prepareExitMotion(root)
    let ghost = session.layer.sublayers!.last!
    let image = ghost.contents as! CGImage
    func pixel(_ x: CGFloat, _ y: CGFloat) -> (UInt8, UInt8, UInt8, UInt8) {
      let scale = ghost.contentsScale
      let rect = CGRect(x: floor(x * scale), y: floor(y * scale), width: 1, height: 1)
      return centerPixelRGBA(image.cropping(to: rect)!)
    }
    check(view.captures == 1, "the exit must retain the displayed backdrop")
    let face = pixel(11, 16)
    let label = pixel(28, 16)
    if mode == "tap" {
      check(face.0 > 245 && face.1 < 5, "exit kept the shrunken button")
      check(label.0 > 245 && label.2 > 245, "exit lost the released button label")
      check(pixel(8, 8).0 < 5 && pixel(2, 16).1 > 110, "exit lost a corner or its backdrop")
    } else {
      check(
        face.0 < 5 && label.0 < 5 && label.1 > 110, "exit replaced displayed pixels for \(mode)")
    }
  }
}
