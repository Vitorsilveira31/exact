import AppKit

/// The view under the extension, with a page that takes the scrolls named in `pans`.
class Recorder: NSView {
  let handle = OpaquePointer(bitPattern: 1)
  var pans = 0
  var passed = 0
  func leaves(_ direction: CGPoint) -> Bool {
    pans & (abs(direction.x) > abs(direction.y) ? 1 : 2) != 0
  }
  override var isFlipped: Bool { true }
  override func scrollWheel(with event: NSEvent) { passed += 1 }
  override func rightMouseDown(with event: NSEvent) {}
}

/// The buttons that the mouse holds, as `NSEvent.pressedMouseButtons` would say.
var buttonsDown = 0
/// What the surface hears.
var heard: [String] = []
@discardableResult
func exact_world_point(
  _ handle: OpaquePointer, _ phase: UInt8, _ contact: UInt8, _ button: UInt8, _ modifiers: UInt8,
  _ x: Float, _ y: Float, _ time: Double
) -> Bool {
  heard.append("point \(phase) button \(button) keys \(modifiers) at \(x) \(y)")
  return true
}
func exact_world_wheel(
  _ handle: OpaquePointer, _ phase: UInt8, _ momentum: Bool, _ precise: Bool, _ x: Float,
  _ y: Float, _ dx: Float, _ dy: Float
) { heard.append("wheel \(phase) \(momentum) \(precise) by \(dx + 0) \(dy)") }
func exact_world_pinch(
  _ handle: OpaquePointer, _ phase: UInt8, _ x: Float, _ y: Float, _ scale: Float
) { heard.append("pinch \(phase) \(scale)") }

/// AppKit makes no event with a phase or a magnification of ours.
final class Event: NSEvent {
  var at = NSPoint(x: 10, y: 20)
  var button = 0
  var keys: NSEvent.ModifierFlags = []
  var (fingers, runsOut): (NSEvent.Phase, NSEvent.Phase) = ([], [])
  var delta = CGPoint.zero
  var exact = false
  override var locationInWindow: NSPoint { at }
  override var buttonNumber: Int { button }
  override var modifierFlags: NSEvent.ModifierFlags { keys }
  override var timestamp: TimeInterval { 0 }
  override var phase: NSEvent.Phase { fingers }
  override var momentumPhase: NSEvent.Phase { runsOut }
  override var hasPreciseScrollingDeltas: Bool { exact }
  override var scrollingDeltaX: CGFloat { delta.x }
  override var scrollingDeltaY: CGFloat { delta.y }
  override var magnification: CGFloat { 0.25 }
}

func mouse(_ button: Int = 0, _ x: CGFloat = 10, keys: NSEvent.ModifierFlags = []) -> Event {
  let event = Event()
  (event.button, event.at.x, event.keys) = (button, x, keys)
  return event
}
func scroll(
  _ x: CGFloat, _ y: CGFloat, _ phase: NSEvent.Phase = [], momentum: NSEvent.Phase = []
) -> Event {
  let event = Event()
  (event.delta, event.fingers, event.runsOut) = (CGPoint(x: x, y: y), phase, momentum)
  event.exact = !phase.isEmpty || !momentum.isEmpty
  return event
}

func hears(_ view: Recorder) -> Bool {
  (heard, buttonsDown) = ([], 0)
  view.frame = NSRect(x: 0, y: 0, width: 100, height: 100)
  view.mouseMoved(with: mouse())
  view.mouseMoved(with: mouse(0, 200))
  buttonsDown = 1
  view.mouseDown(with: mouse(keys: [.shift, .command]))
  buttonsDown = 3
  view.rightMouseDown(with: mouse(1))
  view.mouseDragged(with: mouse(0, 200))
  view.rightMouseUp(with: mouse(1))
  buttonsDown = 0
  view.mouseUp(with: mouse(0, 200))
  // A menu took this release, and another app the next one.
  view.rightMouseDown(with: mouse(1))
  buttonsDown = 4
  view.otherMouseDown(with: mouse(2))
  buttonsDown = 1
  view.mouseDown(with: mouse())
  buttonsDown = 0
  view.mouseUp(with: mouse())
  view.scrollWheel(with: scroll(0, -1))
  // Up and down stay with the page, with the momentum of such a scroll in any direction.
  view.pans = 2
  view.scrollWheel(with: scroll(0, -5, .began))
  view.scrollWheel(with: scroll(0, -5, .changed))
  view.scrollWheel(with: scroll(-3, 0, momentum: .began))
  view.scrollWheel(with: scroll(-3, 1, .began))
  view.scrollWheel(with: scroll(0, -5, .ended))
  view.scrollWheel(with: scroll(0, -5, momentum: .changed))
  let pinch = Event()
  pinch.fingers = .changed
  view.magnify(with: pinch)
  return view.passed == 3
    && heard == [
      "point 4 button 0 keys 0 at 10.0 80.0",
      "point 0 button 0 keys 9 at 10.0 80.0",
      "point 1 button 0 keys 0 at 200.0 80.0",
      "point 2 button 0 keys 0 at 200.0 80.0",
      "point 5 button 0 keys 0 at 200.0 80.0",
      "point 0 button 2 keys 0 at 10.0 80.0",
      "point 2 button 2 keys 0 at 10.0 80.0",
      "point 0 button 1 keys 0 at 10.0 80.0",
      "point 3 button 1 keys 0 at 10.0 80.0",
      "point 0 button 0 keys 0 at 10.0 80.0",
      "point 2 button 0 keys 0 at 10.0 80.0",
      "wheel 255 false false by 0.0 40.0",
      "wheel 0 false true by 3.0 -1.0",
      "wheel 2 false true by 0.0 5.0",
      "wheel 1 true true by 0.0 5.0",
      "pinch 1 1.25",
    ]
}

for (index, view) in views.enumerated() {
  let right = hears(view)
  precondition(right == (index == 0), "\(type(of: view)): \(heard) passed \(view.passed)")
}
