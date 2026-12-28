import AppKit
import ExactAppModules
import TipKit

import struct ExactModules.CallContext

@main
struct Check {
  @MainActor static func main() throws {
    _ = NSApplication.shared
    let store = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    defer { try? FileManager.default.removeItem(at: store) }
    try FileManager.default.createDirectory(at: store, withIntermediateDirectories: true)
    try Tips.configure([.datastoreLocation(.url(store))])
    let window = NSWindow(
      contentRect: NSRect(x: 0, y: 0, width: 300, height: 150),
      styleMask: [.titled], backing: .buffered, defer: false)
    var events: [String] = []
    var sizes: [CGSize] = []
    let widget = InlineTip(
      events: ExactNativeEvents(
        emit: { _, value in events.append(value) }, onIntrinsicSize: { sizes.append($0) }))
    window.contentView = widget.view
    window.orderFront(nil)
    func until(_ condition: () -> Bool) {
      let deadline = Date(timeIntervalSinceNow: 5)
      while !condition() {
        precondition(Date() < deadline)
        _ = RunLoop.main.run(mode: .default, before: deadline)
        widget.view.layoutSubtreeIfNeeded()
      }
    }
    let add = Lesson(id: "add")
    widget.update(.init(lesson: add.id))
    until { sizes.last?.width == 300 }
    widget.destroy()
    let module = InlineTipModule(context: ExactModuleContext())
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .userGesture,
      userActivation: true, foreground: true)
    Task {
      _ = try await module.completeLesson(context: call, args: .init(lesson: add.id))
    }
    until { !add.shouldDisplay }
    precondition(events.isEmpty && sizes.last == .zero)
    for browse in [true, false] {
      let lesson = Lesson(id: browse ? "browse" : "close")
      sizes.removeAll()
      widget.update(.init(lesson: lesson.id))
      until { sizes.last?.width == 300 && sizes.last!.height > 1 }
      let count = sizes.count
      widget.view.layout()
      precondition(sizes.count == count)
      window.setContentSize(NSSize(width: 220, height: 150))
      until { sizes.last?.width == 220 }
      precondition(widget.view.subviews.first?.frame.width == 220)
      if browse {
        widget.browse(lesson)
        widget.browse(lesson)
      } else {
        lesson.invalidate(reason: .tipClosed)
      }
      until { !events.isEmpty }
      precondition(events.count == 1 && events[0].contains(browse ? "\"browse\"" : "\"dismissed\""))
      precondition(widget.view.subviews.isEmpty && sizes.last == .zero)
      window.setContentSize(NSSize(width: 300, height: 150))
      events.removeAll()
      widget.destroy()
      widget.update(.init(lesson: lesson.id))
      until { !events.isEmpty }
      precondition(events.count == 1 && events[0].contains("\"dismissed\""))
      precondition(widget.view.subviews.isEmpty)
      events.removeAll()
    }
    widget.destroy()
  }
}
