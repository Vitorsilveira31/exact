import AppKit

struct CallContext {}
struct WindowResize: Equatable {
  let active: Bool
  let completed: Int64
}
enum ModuleCallError: Error {
  case declaredRefusal(reason: String)
}

@MainActor class ExactModule {
  let context = Context()
  func destroy() {}
}

final class Geometry: NSObject {
  let isInteractivelyResizing: Bool
  init(_ active: Bool) { isInteractivelyResizing = active }
}

final class Window: NSWindow {
  var dragging = false
  override var inLiveResize: Bool { dragging }
}

@MainActor final class Context: NSObject {
  private let own = Window(
    contentRect: NSRect(x: 0, y: 0, width: 480, height: 320), styleMask: [.resizable, .titled],
    backing: .buffered, defer: true)
  @objc dynamic var effectiveGeometry = Geometry(false)

  func window(_: CallContext) throws -> NSWindow { own }
  func windowScene(_: CallContext) throws -> Context { self }

  func drag(_ active: Bool) {
    own.dragging = active
    let name =
      active ? NSWindow.willStartLiveResizeNotification : NSWindow.didEndLiveResizeNotification
    NotificationCenter.default.post(name: name, object: own)
    effectiveGeometry = Geometry(active)
  }

  func resize() {
    own.setContentSize(NSSize(width: 420, height: 320))
    effectiveGeometry = Geometry(effectiveGeometry.isInteractivelyResizing)
  }
}

@main struct Main {
  @MainActor static func main() async throws {
    _ = NSApplication.shared
    let first = WindowResizeModule()
    let other = WindowResizeModule()
    let a = first.windowResize(context: CallContext())
    let b = other.windowResize(context: CallContext())
    other.context.resize()
    first.context.drag(true)
    first.context.resize()
    let joined = first.windowResize(context: CallContext())
    first.context.drag(true)
    first.context.drag(false)
    first.context.drag(false)
    first.context.drag(true)
    first.context.drag(false)
    let late = first.windowResize(context: CallContext())

    // One reader replaces another in the same turn.
    var old: WindowResizeModule.Stream? = first.windowResize(context: CallContext())
    old = nil
    let replaced = first.windowResize(context: CallContext())
    await Task { @MainActor in }.value
    first.context.drag(true)
    first.context.drag(false)

    // The last reader leaves, and the next one opens during a drag.
    let alone = WindowResizeModule()
    old = alone.windowResize(context: CallContext())
    old = nil
    await Task { @MainActor in }.value
    precondition(alone.context.observationInfo == nil, "Observes without a reader")
    alone.context.drag(true)
    let during = alone.windowResize(context: CallContext())
    alone.context.drag(false)

    for module in [first, other, alone] { module.destroy() }
    let idle = WindowResize(active: false, completed: 0)
    let edges = (0..<3).flatMap {
      [WindowResize(active: true, completed: $0), WindowResize(active: false, completed: $0 + 1)]
    }
    let one = Array(edges.prefix(2))
    for (stream, expected) in [
      (a, [idle] + edges), (b, [idle]), (joined, edges), (late, [idle] + one),
      (replaced, [idle] + one), (during, one),
    ] {
      var actual = [WindowResize]()
      for try await value in stream { actual.append(value) }
      precondition(actual == expected, "Expected \(expected), got \(actual)")
    }
  }
}
