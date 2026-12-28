import AppKit

final class SurfaceInput {}
extension SurfaceView {
  func listen() {}
}

/// The view under the surface's, with a handle in place of a mounted surface.
class MacWorldView: NSView {
  var surfaceName = "terminal"
  var handle: OpaquePointer?
  var failure: String?
  var commands: [String] = []
  var keys = 0
  func mountIfNeeded() { handle = OpaquePointer(Unmanaged.passUnretained(self).toOpaque()) }
  func drainWorldOutputs() {}
  func fail(_ message: String) { failure = message }
  func sendCommand(_ text: String) { commands.append(text) }
  func sendKeyEvent(_ event: NSEvent, down: Bool) -> Bool {
    if handle != nil { keys += 1 }
    return handle != nil
  }
}

final class SessionView: NSView {
  typealias SurfaceBase = MacWorldView
  struct Node { let generation: UInt32 = 1 }
  struct Snapshot { func node(_ id: UInt32) -> Node? { Node() } }
  let session = OpaquePointer(bitPattern: 1)
  let snapshot: Snapshot? = Snapshot()
  var views: [UInt32: NSView] = [:]
  var takesSurfaceEvents = true
  var events: [String] = []
  func postSurfaceEvent(_ id: UInt32, _ value: String, failed: Bool = false) {
    let kind = failed ? "imageerror" : "message"
    events.append("\(id) \(kind) \(value)")
  }
}

@MainActor func panesAreApart() -> Bool {
  heard = Heard()
  let host = SessionView(frame: .zero)
  func add(_ id: UInt32, _ name: String = "terminal") -> SurfaceView {
    let view = SurfaceView(frame: .zero)
    view.surfaceName = name
    view.attach(to: host, id)
    host.views[id] = view
    view.mountIfNeeded()
    return view
  }
  let (first, second, log) = (add(1), add(2), add(3, "log"))
  first.setAccessibilityLabel("Shell")
  for start in 0...1 {
    let lines = (start..<start + 60).map { "📁 \($0)" }
    let text = lines.joined(separator: "\n")
    let cursor = lines[0].utf16.count + 1
    first.describe(text, ExactWorldRows(height: 10, selected: cursor, selected_len: start * 2))
    guard first.accessibilityRole() == .staticText, first.accessibilityLabel() == "Shell",
      first.accessibilityValue() as? String == text,
      first.accessibilityInsertionPointLineNumber() == 1,
      first.accessibilitySelectedText() == (start == 0 ? "" : "📁")
    else { return false }
    for (i, line) in lines.enumerated() {
      let range = first.accessibilityRange(forLine: i)
      guard first.accessibilityLine(for: range.location) == i,
        first.accessibilityString(for: range) == line + (i < 59 ? "\n" : "")
      else { return false }
    }
  }
  // The reader stops while text is selected.
  noted = []
  first.describe("", ExactWorldRows())
  guard first.accessibilityRole() == .image, noted == [.valueChanged] else { return false }
  let given = [first, second, log].map { heard.args[$0.handle!] }

  heard.sent[second.handle!] = ["title"]
  second.drainWorldOutputs()
  heard.posts = [("terminal", "newest")]
  drainMacWorldCommands(host)
  _ = forwardMacWorldKey(host, event: NSEvent(), down: true)

  let (fourth, fifth) = (add(4), add(5))
  fifth.drainWorldOutputs()
  // The one that ended holds no place, and a new one gets that of the one that left.
  host.views[1] = nil
  let sixth = add(6)
  return given == ["1", "2", "3"]
    && [first, second, log].map(\.commands) == [["newest"], ["newest"], []]
    && [first, second, log].map(\.keys) == [1, 0, 0]
    && [second, log, fourth, sixth].allSatisfy { $0.handle != nil && $0.failure == nil }
    && fifth.handle == nil
    && host.events == [
      "2 message title",
      "5 imageerror At most 4 app surfaces can be mounted at a time. "
        + "Remove one before showing \"terminal\".",
    ]
}
