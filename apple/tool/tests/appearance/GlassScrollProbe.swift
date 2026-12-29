extension Snapshot {
  func subtree(_ roots: [UInt32]) -> [UInt32] { roots }
  func buttonCaption(_ ids: [UInt32]) -> (first: UInt32?, title: String) { (nil, "") }
  func buttonTitleInk(_ caption: UInt32?, button: UInt32) -> ExactSceneTextColour? { nil }
}

extension SessionView {
  func platformFont(_ id: UInt32) -> UIFont { .systemFont(ofSize: 16) }
  func mount(
    _ id: UInt32, ordering: Bool, tail: Bool, framing: Bool,
    lastView: inout [ObjectIdentifier: UIView], lastLayer: inout [ObjectIdentifier: CALayer]
  ) {}
}

func refreshGradient(_ view: UIView) {}

func scrollPaintMargin(_ scene: Snapshot, _ id: UInt32) -> CGSize {
  id == 5 ? CGSize(width: 0, height: 4) : .zero
}

@MainActor func clipMaterialCornersHook(_ host: SessionView, _ id: UInt32, _ layer: CALayer?) {
  host.clipMaterialCorners(id, layer)
}

@MainActor func cornerCurveHook(_ host: SessionView, _ id: UInt32) -> CALayerCornerCurve {
  id == 1 ? .continuous : .circular
}

private final class Finger: UITouch {
  var x: CGFloat = 5
  override func location(in view: UIView?) -> CGPoint { CGPoint(x: x, y: 12) }
}

@main @MainActor
struct GlassScrollProbe {
  // The stationary box in the admission hint keeps its material over the viewport.
  static func checkScrollWrapper() {
    let host = SessionView(frame: CGRect(x: 0, y: 0, width: 120, height: 80))
    let scroll = SceneScroll(frame: host.bounds)
    let panel: UIView =
      CommandLine.arguments.contains("direct") ? scroll : SceneBox(frame: host.bounds)
    panel.tag = 1
    host.addSubview(panel)
    host.views[1] = panel
    var node = ExactSceneNode()
    node.node = 1
    host.snapshot!.nodes[1] = node
    var material = ExactSceneMaterial()
    material.node = 1
    material.material = 21
    host.snapshot!.materials[1] = material
    host.syncMaterialFace(1)
    let glass = panel.subviews[0] as! UIVisualEffectView
    if panel !== scroll { host.materialMountTarget(for: panel).addSubview(scroll) }
    scroll.contentSize = CGSize(width: 120, height: 400)
    let row = UIView(frame: CGRect(x: 0, y: 230, width: 120, height: 20))
    scroll.addSubview(row)
    scroll.contentOffset.y = 200
    host.layoutIfNeeded()
    precondition(glass.convert(glass.bounds, to: host) == host.bounds, "the material scrolled")
    precondition(row.convert(row.bounds, to: host).minY == 30, "the row stayed still")
  }

  static func main() {
    checkScrollWrapper()
    let host = SessionView(frame: CGRect(x: 0, y: 0, width: 140, height: 80))
    let scene = host.snapshot!
    let outer = SceneScroll(frame: host.bounds)
    host.addSubview(outer)
    let scroll = SceneScroll(frame: CGRect(x: 20, y: 20, width: 100, height: 40))
    scroll.host = host
    scroll.tag = 1
    host.views[1] = scroll
    outer.addSubview(scroll)
    var node = ExactSceneNode()
    node.node = 1
    node.width = 100
    node.height = 40
    scene.nodes[1] = node
    var clip = ExactSceneClipRect()
    clip.width = 100
    clip.height = 40
    scene.clips[1] = clip
    host.style(1)

    let chip = SceneControl(frame: CGRect(x: 0, y: 8, width: 36, height: 24))
    chip.tag = 2
    host.views[2] = chip
    node.node = 2
    node.flags = SceneFlag.pressable
    scene.nodes[2] = node
    var material = ExactSceneMaterial()
    material.node = 2
    material.material = 21
    scene.materials[2] = material
    host.syncMaterialFace(2)
    scroll.addSubview(chip)
    host.syncMaterialFace(2)
    guard #available(iOS 26, *) else {
      precondition(chip.gestureRecognizers?.isEmpty ?? true, "the blur fallback observed presses")
      return
    }
    precondition(scroll.clipsToBounds && scroll.layer.mask == nil, "idle glass enlarged the clip")
    precondition(chip.gestureRecognizers?.count == 1, "reapplying glass duplicated the observer")
    let center = CGPoint(x: 18, y: 12)
    let content = host.materialMountTarget(for: chip)
    guard let target = chip.hitTest(center, with: nil) as? UIControl,
      target.isDescendant(of: content), !target.isAccessibilityElement
    else { fatalError("the touch bypassed interactive glass") }
    let events: [UIControl.Event] = [
      .touchDown, .touchDragExit, .touchDragEnter, .touchUpInside, .touchUpOutside, .touchCancel,
    ]
    var received: [UIControl.Event] = []
    for event in events {
      chip.addAction(UIAction { _ in received.append(event) }, for: event)
    }
    func expect(_ sequence: [UIControl.Event], _ reason: String) {
      precondition(received == sequence, "\(reason): \(received)")
      received.removeAll()
    }
    // This probe has no UIApplication to dispatch target-action selectors.
    func send(_ event: UIControl.Event, to button: UIControl) {
      button.enumerateEventHandlers { action, target, events, _ in
        guard events.contains(event) else { return }
        if let action { button.sendAction(action) }
        if let (receiver, selector) = target, let object = receiver as? NSObject {
          object.perform(selector, with: button, with: UIEvent())
        }
      }
    }
    for end: UIControl.Event in [.touchUpInside, .touchUpOutside, .touchCancel] {
      let sequence: [UIControl.Event] = [.touchDown, .touchDragExit, .touchDragEnter, end]
      for event in sequence { send(event, to: target) }
      expect(sequence, "glass lost press events")
    }
    chip.dimsLink = true
    let effect = chip.subviews.first as! UIVisualEffectView
    precondition((effect.effect as? UIGlassEffect)?.isInteractive == true)
    chip.isHighlighted = true
    precondition(chip.layer.animation(forKey: "exact.link") != nil, "missing link dim")
    chip.cancelTracking(with: nil)
    chip.isHighlighted = false
    received.removeAll()
    target.isHighlighted = true
    target.sendActions(for: .touchDown)
    precondition(chip.layer.animation(forKey: "exact.link") == nil, "glass dimmed twice")
    target.cancelTracking(with: nil)
    expect([.touchDown, .touchCancel], "programmatic cancellation")
    target.sendActions(for: .touchCancel)
    send(.touchUpInside, to: target)
    expect([], "a cancelled press ended twice")
    let finger = Finger()
    precondition(target.beginTracking(finger, with: nil))
    target.sendActions(for: .touchDown)
    finger.x += 24
    precondition(!target.continueTracking(finger, with: nil))
    expect([.touchDown, .touchCancel], "scroll cancellation")
    let child = UIControl(frame: chip.bounds)
    content.addSubview(child)
    precondition(chip.hitTest(center, with: nil) === child, "glass intercepted its child")
    child.removeFromSuperview()

    // Stand in for the animated pixels and a clipped sibling. Both extend beyond the port.
    let ink = SceneControl(frame: CGRect(x: -14, y: -14, width: 128, height: 68))
    ink.backgroundColor = .white
    scroll.addSubview(ink)
    func sample() -> (Int, Int) -> Bool {
      let context = CGContext(
        data: nil, width: 140, height: 80, bitsPerComponent: 8, bytesPerRow: 140,
        space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGImageAlphaInfo.none.rawValue)!
      context.translateBy(x: 0, y: host.bounds.height)
      context.scaleBy(x: 1, y: -1)
      host.layer.render(in: context)
      return { x, y in
        context.data!.assumingMemoryBound(to: UInt8.self)[(20 + y) * 140 + 20 + x] > 127
      }
    }
    var visible = sample()
    precondition(visible(5, 20) && !visible(-4, 20), "invalid pixel control")
    func begin(_ view: UIView) -> UIGestureRecognizer {
      guard let press = view.gestureRecognizers?.first else { fatalError("missing glass press") }
      press.touchesBegan([], with: UIEvent())
      return press
    }
    let press = begin(chip)
    host.style(1)
    visible = sample()
    precondition(visible(-7, 20), "clipped the swell")
    precondition(!visible(-9, 20) && !visible(103, 20), "revealed unrelated content")
    precondition(scroll.hitTest(CGPoint(x: -4, y: 20), with: nil) == nil, "expanded hit region")
    precondition(outer.clipsToBounds && outer.layer.mask == nil, "changed the outer scroll")
    let other = SceneControl(frame: CGRect(x: 64, y: 8, width: 36, height: 24))
    other.tag = 3
    scroll.addSubview(other)
    host.views[3] = other
    node.node = 3
    scene.nodes[3] = node
    material.node = 3
    material.material = 22
    scene.materials[3] = material
    host.syncMaterialFace(3)
    _ = begin(other)
    press.reset()
    visible = sample()
    precondition(!visible(-4, 20) && visible(104, 20), "released the wrong chip")
    host.resetRecycledMaterialView(3, other)
    func restored() {
      precondition(scroll.clipsToBounds && scroll.layer.mask == nil, "kept the press mask")
    }
    restored()
    _ = begin(chip)
    target.sendActions(for: .touchDown)
    scene.nodes[2]?.flags = SceneFlag.disabled
    host.syncMaterialFace(2)
    restored()
    precondition(chip.gestureRecognizers?.isEmpty ?? true, "disabled glass still observes presses")
    precondition(target.superview == nil, "disabled glass kept its touch target")
    send(.touchUpInside, to: target)
    expect([.touchDown, .touchCancel], "disabling glass under a finger")
    scene.nodes[2]?.flags = SceneFlag.pressable
    for (kind, group, interactive): (UInt32, UInt32, UInt32) in [(21, 0, 1), (21, 1, 2), (1, 0, 2)]
    {
      scene.materials[2]?.material = kind
      scene.materials[2]?.group = group
      scene.materials[2]?.interactive = interactive
      host.syncMaterialFace(2)
      precondition(chip.gestureRecognizers?.isEmpty ?? true, "inactive material got room")
    }

    // Clockwise from the top left. UIKit draws one corner at no more than half of the shorter side.
    scene.nodes[2]?.width = 36
    scene.nodes[2]?.height = 24
    func corners(_ x: [Float], _ y: [Float]? = nil, material: UInt32? = nil) -> [CGFloat] {
      let y = y ?? x
      var box = ExactScenePaint()
      (box.top_left_x, box.top_left_y) = (x[0], y[0])
      (box.top_right_x, box.top_right_y) = (x[1], y[1])
      (box.bottom_right_x, box.bottom_right_y) = (x[2], y[2])
      (box.bottom_left_x, box.bottom_left_y) = (x[3], y[3])
      scene.paints[2] = box
      if let material { scene.materials[2]?.material = material }
      host.style(2)
      if material != nil { host.syncMaterialFace(2) }
      let effect = chip.subviews.first as! UIVisualEffectView
      precondition((effect.layer.mask != nil) == (material == 1), "wrong mask")
      return [.topLeft, .topRight, .bottomRight, .bottomLeft].map {
        effect.effectiveRadius(corner: $0)
      }
    }
    precondition(corners([10, 4, 6, 0], material: 21) == [10, 4, 6, 0], "glass lost a corner")
    precondition(corners([8, 8, 8, 8]) == [8, 8, 8, 8], "glass kept its old corners")
    precondition(
      corners([10, 6, 6, 0], [4, 6, 6, 0]) == [10, 6, 6, 0], "an ellipse lost its width")
    precondition(corners([30, 0, 0, 10])[3] == 6, "the corners do not fit the box")
    // A box is styled before it is placed.
    scene.nodes[2]?.height = 32
    precondition(corners([30, 0, 0, 10])[3] == 8, "the corners fit the old size")
    scene.nodes[2]?.height = 24
    precondition(corners([10, 4, 6, 0], material: 1) == [0, 0, 0, 0], "a blur kept glass corners")
    precondition(
      corners([10, 4, 6, 0], material: 21) == [10, 4, 6, 0], "glass kept the blur mask")
    precondition(corners([0, 0, 0, 0]) == [0, 0, 0, 0], "glass kept its cleared corners")
    var paint = ExactScenePaint()
    paint.top_right_x = 18
    paint.top_right_y = 12
    scene.paints[1] = paint
    host.style(1)
    _ = begin(chip)
    visible = sample()
    precondition(visible(-7, 20) && !visible(99, 1), "lost the opposite rounded corner")
    scene.paints[1]?.top_right_y = 18
    host.style(1)
    host.clip(1, scroll)
    let face = scroll.layer.mask?.sublayers?.first
    precondition(face?.cornerCurve == .continuous && face?.cornerRadius == 18, "lost the curve")
    visible = sample()
    precondition(visible(-7, 20) && !visible(99, 1), "continuous clip lost the press or corner")
    precondition(
      scroll.hitTest(CGPoint(x: -4, y: 20), with: nil) == nil, "continuous clip took a tap")
    let current = chip.hitTest(center, with: nil) as! UIControl
    precondition(current !== chip, "the touch bypassed remounted glass")
    current.sendActions(for: .touchDown)
    host.retireMaterialView(2, chip)
    send(.touchUpInside, to: current)
    expect([.touchDown, .touchCancel], "retiring glass under a finger")
    precondition(scroll.clipsToBounds && !sample()(-4, 20), "retiring left the mask open")

    scene.paints[1] = nil
    host.style(1)
    scroll.contentSize = CGSize(width: 200, height: 40)
    scroll.contentOffset.x = 5
    chip.frame.origin.x = 5
    host.syncMaterialFace(2)
    let moving = begin(chip)
    precondition(sample()(-7, 20), "ignored the scroll origin")
    precondition(
      scroll.hitTest(CGPoint(x: 1, y: 20), with: nil) == nil, "hit outside scrolled port")
    scroll.contentOffset.x = 10
    restored()
    moving.reset()
    begin(chip).reset()
    restored()
    chip.frame.origin.x = 10
    _ = begin(chip)
    precondition(!scroll.clipsToBounds, "did not reopen at the new edge")
    host.resetRecycledMaterialView(1, scroll)
    restored()
    moving.reset()

    clip.x = 6
    clip.width = 94
    scene.clips[1] = clip
    host.style(1)
    chip.frame.origin.x = 16
    _ = begin(chip)
    visible = sample()
    precondition(visible(2, 20) && !visible(-4, 20), "ignored the inset clip")
    precondition(scroll.hitTest(CGPoint(x: 12, y: 20), with: nil) !== ink, "inset clip took a tap")
    let chart = SceneBox(frame: host.bounds)
    chart.tag = 4
    host.views[4] = chart
    node.node = 4
    node.flags = 0
    scene.nodes[4] = node
    material.node = 4
    scene.materials[4] = material
    applyBoxEdges(chart, 8)
    let children = boxEdgeContent(chart)
    host.syncMaterialFace(4)
    host.syncMaterialFace(4)
    precondition(host.materialMountTarget(for: chart).isDescendant(of: children), "glass escaped")
    _ = corners([8, 8, 8, 8])
    scene.paints[4] = scene.paints[2]
    scene.materials[4]?.material = 1
    host.style(4)
    host.syncMaterialFace(4)
    let blur = children.subviews.first as! UIVisualEffectView
    precondition(blur.layer.cornerRadius == 8, "blur lost its corners on mount")
    host.style(4)
    precondition(blur.layer.cornerRadius == 8, "blur lost its corners on restyle")
    applyBoxEdges(chart, 0)
    precondition(chart.subviews.count == 1 && chart.subviews.first is UIVisualEffectView)
    host.detachMaterialHost()
    precondition(!sample()(2, 20) && scroll.clipsToBounds, "retained room after detach")

    // A shelf that shows its shadows also gives the pressed glass room at its ends.
    chart.removeFromSuperview()
    host.views[5] = scroll
    scroll.tag = 5
    (clip.x, clip.width) = (0, 100)
    scene.clips[5] = clip
    host.clip(5, scroll)
    host.syncMaterialFace(2)
    chip.frame.origin = CGPoint(x: scroll.bounds.minX, y: 8)
    visible = sample()
    precondition(visible(5, -3) && !visible(5, -5) && !visible(-4, 20), "wrong idle margin")
    let swell = begin(chip)
    visible = sample()
    precondition(visible(-7, 20) && !visible(-9, 20), "the margin clipped the swell")
    precondition(scroll.hitTest(CGPoint(x: scroll.bounds.minX - 4, y: 20), with: nil) == nil)
    scroll.contentOffset.x += 5
    precondition(!sample()(-4, 20), "a pan kept the room")
    swell.reset()
    chip.frame.origin.x = scroll.bounds.minX
    begin(chip).reset()
    visible = sample()
    precondition(visible(5, -3) && !visible(-4, 20), "the release lost the margin")
  }
}
