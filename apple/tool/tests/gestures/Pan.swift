import PencilKit

enum SceneNativeEvent {
  case activate, controlchange, hoverenter, hoverleave, focus, blur, key, submit, load, message
}

final class SessionView: UIView {
  var views: [UInt32: UIView] = [:]
  var snapshot: SessionView? { self }
  var header: SessionView { self }
  let revision = 1
  let generation: UInt32 = 1
  func node(_: UInt32) -> SessionView? { self }
  func hiddenInScene(_: UInt32) -> Bool { false }
  func postNativeSize(_: UInt32, _: String, _: (Bool) -> Void) {}
  func deliverNativeViewEvent(nodeId: UInt32, kind: SceneNativeEvent, value: String) {}
}

private func searchCovers(_: SessionView, _: UIView) -> Bool { false }

private final class Drawing: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    ["ink": ExactNativeFactory(for: Drawing.self) { _, _, events in Ink(events: events) }]
  }
}

@MainActor func exactAppModule(_ tag: String) -> (ExactModule.Type, String)? {
  (Drawing.self, tag)
}

private final class Ink: ExactNativeInstance {
  let canvas = PKCanvasView()
  var starts = 0
  override var view: UIView { canvas }
}

extension Ink: ExactTouchOwner {
  func claims(_ touch: UITouch) -> Bool {
    starts += 1
    return touch.type == .pencil
      || (touch.type == .direct && canvas.drawingPolicy == .anyInput)
  }
}

private final class PanTouch: UITouch {
  var kind: UITouch.TouchType = .direct
  override var type: UITouch.TouchType { kind }
  var point = CGPoint(x: 83, y: 170)
  weak var target: UIView?
  override var view: UIView? { target }
  override func location(in view: UIView?) -> CGPoint { view?.convert(point, from: nil) ?? point }
}

private final class TestPan: LayoutPan {
  let touch = PanTouch()
  // Outside event delivery UIKit immediately returns to .possible.
  var refused = false
  override var state: UIGestureRecognizer.State {
    willSet { if newValue == .failed { refused = true } }
  }
  override func location(in view: UIView?) -> CGPoint { touch.point }
  override func velocity(in view: UIView?) -> CGPoint {
    policy & 3 == 2 ? CGPoint(x: 600, y: 1) : CGPoint(x: 1, y: 600)
  }
}

@main struct PanProbe {
  @MainActor static func checkSelection() {
    let card = UIView()
    let text = UITextView()
    text.isEditable = false
    text.isScrollEnabled = false
    text.text = "Select a word"
    card.addSubview(text)
    let hit = UIView()
    text.addSubview(hit)
    var events: [String] = []
    let pan = TestPan { sample in
      switch sample {
      case .move: events.append("move")
      case .release: events.append("release")
      case .cancel: events.append("cancel")
      }
    }
    card.addGestureRecognizer(pan)
    let drag = CGPoint(x: 90, y: 0)
    pan.touch.point = drag
    let word = NSRange(location: 9, length: 4)
    for axis: UInt32 in [0, 3] {
      pan.policy = axis | 4 | 8 | 16
      pan.touchDown(.zero, on: hit)
      text.selectedRange = word
      precondition(!pan.accepts(drag), "a long press claimed the drag before recognition")
      pan.reset()

      pan.touchDown(.zero, on: card)
      precondition(pan.accepts(drag), "selection must stay local to its text")
      pan.reset()

      text.isEditable = true
      text.selectedRange = word
      pan.touchDown(.zero, on: hit)
      precondition(pan.accepts(drag), "editing has its own gesture policy")
      pan.reset()

      text.isEditable = false
      text.selectedRange = NSRange()
      pan.touchDown(.zero, on: hit)
      precondition(pan.accepts(drag), "a fresh swipe must reach the card")
      pan.track(.began, translation: drag, velocity: .zero)
      text.selectedRange = word
      pan.track(.changed, translation: .zero, velocity: .zero)
      text.selectedRange = NSRange()
      pan.track(.ended, translation: drag, velocity: .zero)
      precondition(events == ["move", "cancel"], "selection must interrupt the pan once")
      events.removeAll()
      pan.reset()
    }
  }

  @MainActor static func checkScrollPolicy() {
    let event = UIEvent()
    for (side, point) in [
      CGPoint(x: 20, y: 50), CGPoint(x: 80, y: 50),
      CGPoint(x: 50, y: 20), CGPoint(x: 50, y: 80),
    ].enumerated() {
      for p in [point, CGPoint(x: 50, y: 50), CGPoint(x: -0.25, y: 10)] {
        let box = UIView(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
        let pan = TestPan { _ in fatalError("touch-down sent a sample") }
        box.addGestureRecognizer(pan)
        pan.policy = (Float(20).bitPattern << 1) | (UInt32(side) << 6) | 4
        pan.touch.point = p
        pan.touchesBegan([pan.touch], with: event)
        precondition(pan.refused == (p != point))
      }
    }
    let scroll = UIScrollView(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
    scroll.contentSize = CGSize(width: 100, height: 500)
    let window = UIWindow(frame: scroll.bounds)
    window.addSubview(scroll)
    let scaled = UIView(frame: scroll.bounds)
    scroll.addSubview(scaled)
    scaled.transform = CGAffineTransform(scaleX: 0.5, y: 0.5)
    let gate = TestPan { _ in fatalError("outside pull sent a sample") }
    scaled.addGestureRecognizer(gate)
    gate.touch.target = scaled
    gate.policy = (Float(20).bitPattern << 1) | 4
    gate.touch.point = CGPoint(x: 40, y: 50)
    gate.touchesBegan([gate.touch], with: event)
    let inside = !gate.refused
    gate.reset()
    gate.refused = false
    scaled.transform = scaled.transform.rotated(by: .pi / 2)
    gate.touchesBegan([gate.touch], with: event)
    precondition(!gate.refused, "rotation keeps the left band on the screen's left")
    gate.reset()
    gate.policy |= 1
    gate.touch.point.x = 51
    gate.touchesBegan([gate.touch], with: event)
    let blocks =
      !gate.refused && gate.gestureRecognizerShouldBegin(gate)
      && gate.canPrevent(scroll.panGestureRecognizer)
    precondition(inside && blocks, "scaled band \(inside), none inside scroller \(blocks)")
    let parent = TestPan { _ in }
    scroll.addGestureRecognizer(parent)
    precondition(!parent.gestureRecognizer(parent, shouldRequireFailureOf: gate))
    gate.track(.began, translation: .zero, velocity: .zero)
    gate.track(.ended, translation: CGPoint(x: 0, y: 30), velocity: .zero)
    for axis: UInt32 in [2, 3] {
      let handle = UIScrollView(frame: CGRect(x: 0, y: 0, width: 300, height: 300))
      handle.contentSize = CGSize(width: 600, height: 600)
      let strip = UIScrollView(frame: CGRect(x: 80, y: 160, width: 100, height: 100))
      let row = UIView(frame: strip.bounds)
      handle.addSubview(strip)
      strip.addSubview(row)
      strip.contentSize = strip.bounds.size
      let pan = TestPan { _ in }
      handle.addGestureRecognizer(pan)
      let finger = pan.touch
      finger.target = row
      pan.policy = axis | 4
      pan.touchesBegan([finger], with: event)
      let component = axis == 3 ? \CGPoint.y : \CGPoint.x
      let across = axis == 3 ? \CGPoint.x : \CGPoint.y
      finger.point[keyPath: across] -= 12
      finger.point[keyPath: component] += 2
      pan.touchesMoved([finger], with: event)
      precondition(!pan.refused)
      precondition(
        pan.gestureRecognizerShouldBegin(pan), "total travel outweighs a last sideways movement")
      if axis == 3 {
        strip.contentSize.width = 240
        precondition(
          !pan.gestureRecognizerShouldBegin(pan), "the strip keeps the drag outside its bounds")
        pan.policy = 1 | 4
        precondition(pan.gestureRecognizerShouldBegin(pan), "none blocks scrolling")
        pan.policy = axis | 4
        strip.isScrollEnabled = false
        precondition(pan.gestureRecognizerShouldBegin(pan))
      }
      pan.reset()

      pan.touchesBegan([finger], with: event)
      finger.point[keyPath: component] -= 3.75
      pan.touchesMoved([finger], with: event)
      precondition(!pan.refused, "allow small movements before choosing an axis")
      finger.point[keyPath: component] -= 0.25
      pan.touchesMoved([finger], with: event)
      precondition(pan.refused, "yield to scrolling at four points")
    }
  }

  @MainActor static func checkVerticalCard() {
    let card = UIView()
    let list = UIScrollView(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
    list.contentSize = CGSize(width: 100, height: 240)
    card.addSubview(list)
    var samples: [LayoutPan.Sample] = []
    let pan = TestPan { samples.append($0) }
    card.addGestureRecognizer(pan)
    pan.policy = 2 | 4 | 8
    func drag(from offset: CGFloat, by dy: CGFloat, bounces: Bool = true) {
      pan.reset()
      samples.removeAll()
      list.bounces = bounces
      list.contentOffset.y = offset
      let step = CGPoint(x: 0, y: dy)
      let velocity = CGPoint(x: 0, y: dy * 20)
      pan.touchDown(.zero, on: list)
      pan.touch.point = step
      precondition(pan.gestureRecognizerShouldBegin(pan), "pan-x keeps vertical drags over a list")
      pan.track(.began, translation: step, velocity: velocity)
      pan.track(.ended, translation: CGPoint(x: 0, y: 2 * dy), velocity: velocity)
      guard samples.count == 3, case .move(step) = samples[0], case .move(step) = samples[1],
        case .release(velocity) = samples[2]
      else { preconditionFailure("expected two vertical moves and one release") }
    }
    drag(from: 0, by: -12)
    drag(from: 20, by: 12)
    drag(from: 0, by: 12)
    drag(from: 140, by: -12, bounces: false)
  }

  @MainActor static func checkInk() {
    let card = UIView()
    let box = SceneNativeViewContainer()
    let session = SessionView()
    session.views[1] = box
    card.addSubview(box)
    try! box.configure(nodeId: 1, payload: "ink\0{}", sessionView: session, accepted: true)
    let ink = box.instance as! Ink
    let hit = UIView()
    ink.canvas.addSubview(hit)
    let pan = TestPan { _ in }
    card.addGestureRecognizer(pan)
    pan.delegate = pan
    let touch = pan.touch
    func receives(_ view: UIView) -> Bool {
      touch.target = view
      return pan.delegate!.gestureRecognizer?(pan, shouldReceive: touch) ?? true
    }
    for policy in [PKCanvasViewDrawingPolicy.pencilOnly, .anyInput] {
      ink.canvas.drawingPolicy = policy
      for kind in [UITouch.TouchType.pencil, .direct] {
        touch.kind = kind
        precondition(receives(card))
        let allowed = kind == .direct && policy == .pencilOnly
        guard receives(hit) == allowed else {
          print("wrong ink decision")
          exit(2)
        }
      }
    }
    precondition(ink.starts == 4)
    touch.point = .zero
    precondition(receives(card))
    pan.touchDown(.zero, on: card)
    touch.point = CGPoint(x: 200, y: 0)
    touch.target = hit
    precondition(pan.accepts(touch.point) && ink.starts == 4)
    box.addGestureRecognizer(pan)
    precondition(receives(hit) && receives(box))
    ink.canvas.addGestureRecognizer(pan)
    precondition(receives(hit))
    card.addGestureRecognizer(pan)
    box.removeFromSuperview()
    precondition(receives(hit) && ink.starts == 4)
    card.addSubview(box)
    box.teardown()
    precondition(receives(box))
    precondition(receives(hit))
  }

  @MainActor static func main() {
    checkInk()
    checkVerticalCard()
    checkScrollPolicy()
    checkSelection()
    if #available(iOS 17, *) {
      let surface = InkSurface()
      surface.show("A")
      let first = surface.sheet!
      precondition(first.isAccessibilityElement && first.accessibilityLabel == "Draw A")
      precondition(first.accessibilityTraits.contains(.allowsDirectInteraction))
      precondition(first.accessibilityDirectTouchOptions == [.requiresActivation])
      precondition(first.strokes.isEmpty)
      surface.show("A")
      precondition(surface.sheet === first)
      final class Stroke: UIPanGestureRecognizer {
        override var state: UIGestureRecognizer.State {
          get { .began }
          set {}
        }
      }
      first.drawStroke(Stroke())
      precondition(first.strokes.count == 1)
      first.undoStroke()
      precondition(first.strokes.isEmpty)
      first.drawStroke(Stroke())
      first.clear()
      precondition(first.strokes.isEmpty)
      first.drawStroke(Stroke())
      surface.show("B")
      precondition(first.superview == nil && !first.isAccessibilityElement)
      precondition(!first.accessibilityTraits.contains(.allowsDirectInteraction))
      precondition(surface.sheet!.strokes.isEmpty && surface.sheet!.accessibilityLabel == "Draw B")
      surface.retire()
      precondition(surface.subviews.isEmpty)
    }
    var moves: [CGPoint] = []
    var releases: [CGPoint] = []
    var cancellations = 0
    let gate = LayoutPan { sample in
      switch sample {
      case .move(let point): moves.append(point)
      case .release(let point): releases.append(point)
      case .cancel: cancellations += 1
      }
    }
    gate.policy = 3 | 4 | 8
    let scroll = UIScrollView()
    precondition(gate.canPrevent(scroll.panGestureRecognizer))
    precondition(gate.accepts(CGPoint(x: -20, y: 8)))
    precondition(!gate.accepts(CGPoint(x: 4, y: -9)))
    gate.policy = 2 | 4 | 8
    precondition(!gate.accepts(CGPoint(x: -20, y: 8)))
    precondition(gate.accepts(CGPoint(x: 4, y: -9)))
    func sample(_ state: UIGestureRecognizer.State, _ x: CGFloat, _ y: CGFloat) {
      gate.track(state, translation: CGPoint(x: x, y: y), velocity: CGPoint(x: -612, y: 2))
    }
    sample(.failed, 0, 0)
    precondition(releases.isEmpty)
    let handle = UIView()
    handle.addGestureRecognizer(gate)
    gate.touchDown(CGPoint(x: 84, y: 155), on: handle)
    sample(.began, 86, 170)
    let narrow = gate.policy | (Float(1).bitPattern << 1)
    precondition(!ScrollPolicyPan.interruptsContact(gate.policy, narrow))
    gate.policy = narrow
    sample(.changed, 88, 173)
    sample(.ended, 87, 177)
    gate.reset()
    precondition(moves == [CGPoint(x: 2, y: 15), CGPoint(x: 2, y: 3), CGPoint(x: -1, y: 4)])
    precondition(releases == [CGPoint(x: -612, y: 2)])
    sample(.began, 0, 0)
    sample(.changed, 0, -17)
    sample(.cancelled, 0, -100)
    sample(.ended, 0, -100)
    precondition(moves.count == 4 && moves.last == CGPoint(x: 0, y: -17))
    precondition(releases.count == 2 && releases.last == .zero)
    gate.reset()
    gate.touchDown(CGPoint(x: -4.25, y: 83), on: handle)
    sample(.began, 1.5, 80)
    sample(.failed, 1.5, 78)
    sample(.cancelled, 1.5, 77)
    precondition(moves.last == CGPoint(x: 5.75, y: -3))
    precondition(releases == [CGPoint(x: -612, y: 2), .zero, .zero])
    gate.reset()
    gate.policy = 4 | 8 | 16
    sample(.failed, 0, 0)
    precondition(cancellations == 0)
    sample(.began, 0, 0)
    sample(.cancelled, 0, 30)
    sample(.ended, 0, 30)
    precondition(cancellations == 1 && releases.count == 3 && moves.count == 5)
    gate.reset()
    let childHandle = UIView()
    handle.addSubview(childHandle)
    let child = LayoutPan { _ in }
    childHandle.addGestureRecognizer(child)
    precondition(gate.gestureRecognizer(gate, shouldRequireFailureOf: child))
    precondition(!child.gestureRecognizer(child, shouldRequireFailureOf: gate))
    precondition(!gate.gestureRecognizer(gate, shouldRecognizeSimultaneouslyWith: child))
    gate.policy = 4
    gate.reset()
    let outer = UIScrollView(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
    let inner = UIScrollView(frame: outer.bounds)
    let row = UIView(frame: inner.bounds)
    handle.addSubview(outer)
    outer.addSubview(inner)
    inner.addSubview(row)
    for list in [outer, inner] {
      list.contentSize = CGSize(width: 100, height: 240)
      list.contentInset.top = 12
      list.contentOffset.y = -12
    }
    let down = CGPoint(x: 1, y: 20)
    gate.touchDown(.zero, on: row)
    precondition(gate.accepts(down))
    precondition(!gate.accepts(CGPoint(x: 0, y: -20)), "the list owns an upward drag at its top")
    let refresh = UIRefreshControl()
    inner.refreshControl = refresh
    precondition(!gate.accepts(down), "pan took a pull from the refresh control")
    gate.reset()
    gate.touchDown(.zero, on: row)
    refresh.isEnabled = false
    precondition(gate.accepts(down))
    inner.refreshControl = nil
    outer.contentOffset.y = 0
    precondition(!gate.accepts(down), "the outer list still has content above the row")
    outer.isScrollEnabled = false
    precondition(gate.accepts(down))
    inner.contentOffset.y = 3
    precondition(!gate.accepts(down), "the inner list owns a downward drag below its inset")
    let sideways = CGPoint(x: 30, y: 2)
    precondition(gate.accepts(sideways))
    inner.contentSize.width = 240
    precondition(!gate.accepts(sideways), "the horizontal scroller owns a sideways drag")
    row.removeFromSuperview()
    precondition(!gate.accepts(down))
    gate.reset()
    gate.touchDown(.zero, on: handle)
    sample(.began, 2, 0)
    sample(.ended, 2, 0)
    precondition(moves.count == 6 && releases.count == 3)
    sample(.began, 0, 0)
    gate.retire()
    sample(.ended, 4, 3)
    precondition(moves.count == 6 && releases.count == 3)
    for policy: UInt32 in [4 | 8 | 16, 4 | 8] {
      for began in [false, true] {
        var events: [String] = []
        let card = UIView()
        let button = UIButton()
        card.addSubview(button)
        var recognizer: LayoutPan!
        recognizer = LayoutPan { sample in
          switch sample {
          case .move: events.append("move")
          case .cancel:
            events.append("cancel")
            recognizer.track(.ended, translation: .zero, velocity: sideways)
          case .release(let velocity):
            precondition(velocity == .zero)
            events.append("zero")
          }
        }
        recognizer.policy = policy
        card.addGestureRecognizer(recognizer)
        recognizer.touchDown(.zero, on: button)
        if began { recognizer.track(.began, translation: sideways, velocity: sideways) }
        let interrupt = recognizer.retire()
        card.removeGestureRecognizer(recognizer)
        interrupt?()
        recognizer.track(.ended, translation: sideways, velocity: sideways)
        precondition(events == (began ? ["move", policy & 16 != 0 ? "cancel" : "zero"] : []))
        precondition(card.subviews.first === button && button.isUserInteractionEnabled)
      }
    }
    print("incremental pan passed")
  }
}
