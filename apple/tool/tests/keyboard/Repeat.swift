import UIKit

struct HeldKeyFocus { let id: UInt32? }
let sendsKeyTarget = true
let sendsKeyCaps = true

// This module's own clock replaces Foundation's for `SurfaceKeys`. The test moves it.
typealias Seconds = Double
struct Date {
  let time: Seconds
  init(timeIntervalSinceNow delay: Seconds) { time = clock.now + delay }
}
final class Timer {
  var next: Seconds
  let interval: Seconds
  let block: @Sendable (Timer) -> Void
  init(fire: Date, interval: Seconds, repeats: Bool, block: @escaping @Sendable (Timer) -> Void) {
    (next, self.interval, self.block) = (fire.time, interval, block)
  }
  func invalidate() { clock.timers.removeAll { $0 === self } }
}
struct RunLoop {
  enum Mode { case common }
  static let main = RunLoop()
  func add(_ timer: Timer, forMode _: Mode) { clock.timers.append(timer) }
}
final class Clock {
  var now = 0.0
  var timers: [Timer] = []
  func move(by seconds: Seconds) {
    let end = now + seconds + 0.001
    while let due = timers.min(by: { $0.next < $1.next }), due.next <= end {
      now = due.next
      due.next += due.interval
      due.block(due)
    }
    now = end - 0.001
  }
}
nonisolated(unsafe) let clock = Clock()

enum SceneFlag {
  static let disabled: UInt32 = 1
  static let fieldKey: UInt32 = 2
  static let focusable: UInt32 = 4
  static let fieldEditable: UInt32 = 8
  static let keyCapture: UInt32 = 16
}
enum SceneKind: UInt32 { case box, field, canvas }
struct ExactSceneNode {
  var node: UInt32 = 1
  var generation: UInt32 = 1
  var flags = SceneFlag.fieldKey | SceneFlag.focusable
  var kind = SceneKind.box.rawValue
}
struct NativeTarget { var target = ExactSceneNode() }
final class Snapshot {
  let hasModal = false
  func node(_ id: UInt32) -> ExactSceneNode? {
    id == 2 ? ExactSceneNode(node: id, flags: SceneFlag.focusable) : ExactSceneNode()
  }
  func inert(_: UInt32) -> Bool { false }
  func displayNone(_: UInt32) -> Bool { false }
  func parent(_ id: UInt32) -> Int64 { id == 2 ? 1 : -1 }
  func nativeTarget(_ id: UInt32) -> NativeTarget? { NativeTarget() }
}
enum Input { case key, activate }
final class SessionView: UIView {
  var views: [UInt32: UIView] = [:]
  var snapshot: Snapshot? = Snapshot()
  var heldKeys: [UIKeyboardHIDUsage: HeldKey] = [:]
  var mountedRoots: [UInt32] = []
  var heard: [String] = []
  @discardableResult func nativeInput(_: NativeTarget, _: Input, value: String) -> Bool {
    heard.append(value.replacingOccurrences(of: "\n", with: " "))
    return true
  }
}
final class ScreenController: UIViewController {
  var sessions: [SessionView] = []
  var soleSession: SessionView? { sessions.first }
}
class PlatformBox: UIView {}

final class Front: UIWindow { override var isKeyWindow: Bool { true } }
// The test opens `KeyBox` for this subclass, which types without a running app.
final class Surface: KeyBox {
  var shown: UIWindow? = Front()
  var typing = true
  override var window: UIWindow? { shown }
  override var isFirstResponder: Bool { typing }
}
final class Key: UIKey {
  var usage = UIKeyboardHIDUsage.keyboardA
  var typed = "a"
  override var keyCode: UIKeyboardHIDUsage { usage }
  override var characters: String { typed }
  override var charactersIgnoringModifiers: String { typed }
  override var modifierFlags: UIKeyModifierFlags { modifiers }
}
nonisolated(unsafe) var modifiers: UIKeyModifierFlags = []
final class Press: UIPress {
  private let held = Key()
  override var key: UIKey? { held }
}

@main @MainActor
struct Repeat {
  static func check(_ held: Bool, _ message: String) {
    guard held else {
      print("FAIL: \(message)")
      exit(2)
    }
  }

  static func holding(_ surface: Surface) -> (SessionView, Set<UIPress>) {
    let session = SessionView()
    session.views[1] = surface
    surface.tag = 1
    surface.keys.update(session, ExactSceneNode(), enabled: true)
    let press: Set<UIPress> = [Press()]
    // The key window sends the first press.
    session.receiveKey(Key(), 1, session.snapshot!, focus: 1, composing: false)
    surface.pressesBegan(press, with: nil)
    return (session, press)
  }

  static func main() {
    let key = Key()
    for (hid, typed, expected) in [
      (0x1e, "1", "1\nDigit1"), (0x59, "1", "1\nNumpad1"), (0x62, "0", "0\nNumpad0"),
      (0x28, "\r", "Enter\nEnter"), (0x58, "\r", "Enter\nNumpadEnter"),
      (0x57, "+", "+\nNumpadAdd"), (0x63, ",", ",\nNumpadDecimal"),
    ] as [(UIKeyboardHIDUsage.RawValue, String, String)] {
      key.usage = UIKeyboardHIDUsage(rawValue: hid)!
      key.typed = typed
      let payload = keyboardPayload(key, repeated: false, composing: false)
      check(payload == "\(expected)\nfalse\nfalse", "HID \(hid): \(payload)")
    }

    let first = "a KeyA false false"
    let again = "a KeyA true false"
    func ends(_ message: String, _ stop: (Surface, Set<UIPress>) -> Void) {
      let surface = Surface()
      let (session, press) = holding(surface)
      clock.move(by: 0.4)
      check(session.heard == [first, again], "\(message): \(session.heard)")
      stop(surface, press)
      clock.move(by: 2)
      check(session.heard.count == 2, "\(message) did not end the repeat")
      check(clock.timers.isEmpty, "\(message) kept a timer")
    }

    let surface = Surface()
    let (session, press) = holding(surface)
    clock.move(by: 0.39)
    check(session.heard == [first], "a key repeated before the delay")
    clock.move(by: 0.31)
    check(
      session.heard == [first] + Array(repeating: again, count: 4), "a held key missed its interval"
    )
    surface.pressesEnded(press, with: nil)
    clock.move(by: 2)
    check(session.heard.count == 5, "a released key repeated")

    ends("a cancelled press") { $0.pressesCancelled($1, with: nil) }
    ends("a lost focus") { surface, _ in surface.typing = false }
    ends("a lost window") { surface, _ in surface.shown = nil }

    let box = Surface()
    _ = holding(box)
    _ = box.resignFirstResponder()
    check(clock.timers.isEmpty, "blur kept the held key")

    modifiers = .alternate
    let away = Surface()
    let (left, _) = holding(away)
    let chord = "Alt+\(first)"
    let screen = ScreenController()
    screen.sessions = [left]
    let front = KeyWindow()
    front.rootViewController = screen
    let observer = SessionView.releaseKeysWhenInactive(front)
    let leaves = UIScene.willDeactivateNotification
    NotificationCenter.default.post(name: leaves, object: nil)
    check(left.heard == [chord], "another scene released the key")
    NotificationCenter.default.post(name: leaves, object: front.windowScene)
    clock.move(by: 2)
    // The person can let go of Option too before the scene is active again.
    check(
      left.heard == [chord, "\(first) up"], "an inactive scene kept its held key: \(left.heard)")
    check(clock.timers.isEmpty, "an inactive scene kept a timer")
    observer.map(NotificationCenter.default.removeObserver)

    left.heard = []
    away.keys.type("b")
    check(
      left.heard == ["b  false false", "b  false false up"],
      "a software key did not go up: \(left.heard)")
    modifiers = [.alphaShift, .numericPad]
    let caps = keyboardPayload(Key(), repeated: false, composing: false)
    check(caps == "CapsLock+a\nKeyA\nfalse\nfalse", "lock keys: \(caps)")
    checkEventFacts(front, left)
    print("KEY_REPEAT_PASSED")
  }
}
