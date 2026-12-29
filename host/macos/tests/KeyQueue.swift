import AppKit

let macCoreOffMain = true

struct ExactSceneTarget {
  let revision: UInt64
  let node: UInt32
  let generation: UInt32
}
struct SceneNode { let generation: UInt32 = 1 }
struct SceneHeader { let revision: UInt64 = 1 }
struct Authority { var raw = 0 }
final class Snapshot {
  let authority: Authority? = Authority()
  let header = SceneHeader()
  func node(_ id: UInt32) -> SceneNode? { SceneNode() }
}
let macFocusEvents = false
let macMouseActivation: UInt32? = nil

// The test answers for the worker, with the rules of `KeyCompletion`.
nonisolated(unsafe) var waiting: UInt64 = 0
nonisolated(unsafe) var ready: UInt64 = 0
nonisolated(unsafe) var posted: [(key: String, request: UInt64)] = []
func exact_worker_key_needs_wake(_: UnsafeMutableRawPointer, _ request: UInt64) -> Bool {
  if ready == request { return false }
  waiting = request
  return true
}
func exact_worker_shortcut(
  _: UnsafeMutableRawPointer, _: inout ExactSceneTarget, _: Int, _: UInt64
) -> Bool { true }
func postAppNativeEventWithRequest(
  _: UnsafeMutableRawPointer, _ target: ExactSceneTarget, _: UInt32, _ request: UInt64,
  _ value: String, _: Snapshot
) -> Bool {
  posted.append((value, request))
  heard += "+\(value)\(target.node)"
  return true
}
struct MacKeyFocus {}
func macKeyboardPayload(
  _ focus: MacKeyFocus, _ node: UInt32, _ event: NSEvent, composing: Bool, up: Bool = false,
  held: NSEvent.ModifierFlags? = nil
) -> String {
  event.characters!
}
// Every press and release in the order the elements heard them.
nonisolated(unsafe) var heard = ""
func macModifier(_: UInt16) -> (flag: NSEvent.ModifierFlags, side: UInt)? { nil }
func postAppNativeEvent(
  _: UnsafeMutableRawPointer, _ target: ExactSceneTarget, _: UInt32, _ value: String, _: Snapshot
) -> Bool {
  heard += "-\(value)\(target.node)"
  return true
}
@MainActor func macInputWindow(_ host: SessionView) -> NSWindow? { host.window }
@MainActor func macKeyRecipient(_ host: SessionView, _ input: NSWindow, _ event: NSEvent)
  -> NSWindow?
{
  input
}
@MainActor func dispatchAppChord(_: SessionView, _: NSEvent) -> Bool { false }
@MainActor func routeAppEditorKey(_: SessionView, _: NSWindow, _: NSEvent) -> Bool { false }
@MainActor func replayMacEdit(_: SessionView, _: NSWindow, _: NSEvent) -> Bool { false }

@MainActor final class SessionView {
  var window: NSWindow?
  let session: UnsafeMutableRawPointer? = UnsafeMutableRawPointer(bitPattern: 1)
  let snapshot: Snapshot? = Snapshot()
  let isWindowKey = true
  let retired = false
  let routeSheets: (front: NSWindow?, Void) = (nil, ())
  var editorData: (delivered: NSEvent?, Void) = (nil, ())
  var shortcutInput = AppShortcutInput()
  let heldKeys = MacHeldKeys()
  func take() {}
  func hearModifier(_ event: NSEvent) {
    if !shortcutInput.hold(event, self) { heard += "^" }
  }
  var macKeyFocus: MacKeyFocus { MacKeyFocus() }
  func activeFocusedMacNodeId() -> UInt32? { 1 }
  func performAccessiblePress(_: UInt32, shortcut: Bool, queuedGeneration: UInt32) -> Bool { true }
}
final class Editor: NSTextView {
  var typed = ""
  var marked = false
  override func hasMarkedText() -> Bool { marked }
  override func keyDown(with event: NSEvent) { typed += event.characters! }
}
final class KeyWindow: NSWindow {
  let host = SessionView()
  let editor = Editor(frame: .zero)
  var focused: UInt32 = 1
  override func sendEvent(_ event: NSEvent) {
    if event.type == .keyUp { return host.heldKeys.release(event, host) }
    let target = ExactSceneTarget(revision: 1, node: focused, generation: 1)
    if host.editorData.delivered !== event {
      if host.shortcutInput.hold(event, host) { return }
      precondition(
        host.shortcutInput.postKey(
          host, host.session!, target, host.snapshot!, event, composing: editor.marked))
      host.heldKeys.press(event, target, host)
      host.editorData.delivered = event
      if event.characters == "↓", !editor.marked,
        host.shortcutInput.holdDefaultAction(host, event, editor, target)
      {
        return
      }
    }
    editor.keyDown(with: event)
  }
}

MainActor.assumeIsolated {
  let window = KeyWindow(
    contentRect: NSRect(x: 0, y: 0, width: 80, height: 40), styleMask: .borderless,
    backing: .buffered, defer: true)
  window.host.window = window
  window.contentView = window.editor
  precondition(window.makeFirstResponder(window.editor))

  func type(_ keys: String, up: Bool = false) {
    for key in keys.map(String.init) {
      window.sendEvent(
        NSEvent.keyEvent(
          with: up ? .keyUp : .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
          windowNumber: 0, context: nil, characters: key, charactersIgnoringModifiers: key,
          isARepeat: false, keyCode: UInt16(key.utf16.first!))!)
    }
  }
  @MainActor func answer(prevented: Bool = false) {
    let request = posted.last!.request
    guard waiting == request else {
      ready = request
      return
    }
    window.host.shortcutInput.finish(window.host, request, prevented: prevented)
  }
  func until(_ name: String, _ ready: () -> Bool) {
    let limit = Date().addingTimeInterval(20)
    while !ready() {
      if Date() > limit { fatalError("\(name): \(window.editor.typed)") }
      _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
    }
  }
  func expect(_ typed: String, _ name: String) { until(name) { window.editor.typed == typed } }

  type("↓a")
  precondition(window.editor.typed.isEmpty && posted.map(\.key) == ["↓"], "a key overtook Down")
  answer()
  expect("↓a", "allowed Down")
  answer()
  type("↓b")
  answer(prevented: true)
  expect("↓ab", "prevented Down")
  type("↓c")
  answer()
  // Down is now held itself, with C still behind it.
  until("replayed Down") { posted.last!.key == "↓" }
  answer()
  expect("↓ab↓c", "Down in a queue")
  answer()

  // Dead keys and input methods run ahead of the worker.
  window.editor.typed = ""
  type("k")
  window.editor.marked = true
  type("o")
  precondition(window.editor.typed == "ko", "composition waited")
  window.editor.marked = false
  type("c")
  precondition(window.editor.typed == "ko", "a key overtook the composition")
  answer()
  expect("koc", "after composition")
  answer()

  // A silent worker gets one second. Then every held key arrives in order.
  window.editor.typed = ""
  type("↓de")
  precondition(window.editor.typed.isEmpty, "a key overtook a silent worker")
  expect("↓de", "after the limit")
  type("f↓")
  precondition(window.editor.typed == "↓def↓", "waited for a late worker")
  // Its next answer brings the order and the veto back.
  answer()
  type("↓")
  precondition(window.editor.typed == "↓def↓", "Down ignored a worker that is back")
  expect("↓def↓↓", "the second limit")
  answer()
  type("↓g")
  answer(prevented: true)
  expect("↓def↓↓g", "a veto after the limit")
  answer()

  // The limit and the answer can meet in one turn of the main queue.
  window.editor.typed = ""
  type("↓")
  Thread.sleep(forTimeInterval: 1.2)
  answer()
  RunLoop.main.run(until: Date().addingTimeInterval(0.1))
  precondition(window.editor.typed == "↓", "Down at the limit")
  type("↓h")
  precondition(window.editor.typed == "↓", "the queue stayed open after an answer")
  answer(prevented: true)
  expect("↓h", "a veto after an answer at the limit")
  answer()

  // The limit also holds behind a key the editor already has.
  window.editor.typed = ""
  type("ij")
  precondition(window.editor.typed == "i", "a key overtook the one before it")
  expect("ij", "a plain key after the limit")
  answer()

  // A release follows its own press, and goes to the element that heard that press.
  func hears(_ order: String, _ name: String) {
    until("\(name): \(heard)") { heard == order }
    heard = ""
  }
  type("↓abcdefghijko", up: true)
  heard = ""
  type("k")
  type("k", up: true)
  hears("+k1-k1", "a release behind its press")
  type("l")
  type("l", up: true)
  precondition(heard.isEmpty, "a release overtook its press: \(heard)")
  window.focused = 2
  answer()
  hears("+l2-l2", "a queued press and its release")
  answer()
  type("m")
  window.focused = 1
  type("m", up: true)
  hears("+m2-m2", "a release after the focus moved")
  answer()
  // A modifier key waits for the keys before it, and only for those.
  @MainActor func modifier() {
    let event = NSEvent.keyEvent(
      with: .flagsChanged, location: .zero, modifierFlags: .option, timestamp: 0,
      windowNumber: 0, context: nil, characters: "", charactersIgnoringModifiers: "",
      isARepeat: false, keyCode: 58)!
    window.host.hearModifier(event)
  }
  type("p")
  modifier()
  hears("+p1^", "a modifier key behind a key that the worker has")
  type("q")
  modifier()
  precondition(heard.isEmpty, "a modifier key overtook a key: \(heard)")
  answer()
  hears("+q1^", "a modifier key behind a queued key")
  answer()
  type("pq", up: true)
  heard = ""
  // Another element hears the repeat, so the first one hears a release.
  type("n")
  window.focused = 2
  answer()
  type("n")
  type("n", up: true)
  hears("+n1+n2-n1-n2", "a repeat at another element")
  answer()
  type("o")
  NotificationCenter.default.post(name: NSApplication.didResignActiveNotification, object: nil)
  type("o", up: true)
  hears("+o2-o2", "a release at the end of the active app")
}
