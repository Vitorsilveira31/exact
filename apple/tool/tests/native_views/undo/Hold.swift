import AppKit
import ExactAppModules

// Exercise keyboard focus without taking it from another application.
final class FocusWindow: NSWindow {
  override var isKeyWindow: Bool { true }
}

@main
struct Hold {
  @MainActor static func main() {
    let app = NSApplication.shared
    let window = FocusWindow(
      contentRect: NSRect(x: 0, y: 0, width: 88, height: 44),
      styleMask: [.titled], backing: .buffered, defer: false)
    let (fires, sink) = AsyncStream<Int>.makeStream()
    DispatchQueue.main.asyncAfter(deadline: .now() + 10) { sink.finish() }
    var count = 0
    var lastFire = ContinuousClock.now
    var interval = Duration.zero
    var onLast: (() -> Void)?
    let events = ExactNativeEvents(
      emit: { _, value in
        precondition(value.contains("\"fired\""))
        let now = ContinuousClock.now
        interval = now - lastFire
        lastFire = now
        count += 1
        onLast?()
        sink.yield(count)
      }, onIntrinsicSize: { _ in })
    func mount() -> RepeatButton {
      let button = RepeatButton(events: events)
      button.update(.init(title: "Undo", enabled: true))
      window.contentView = button.view
      window.orderFront(nil)
      button.view.layoutSubtreeIfNeeded()
      button.view.display()
      return button
    }
    func mouse(_ type: NSEvent.EventType, outside: Bool = false) {
      let bounds = window.contentView!.bounds
      let point = NSPoint(x: outside ? -100 : bounds.midX, y: bounds.midY)
      window.sendEvent(
        NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: 1)!)
    }
    func space(
      _ type: NSEvent.EventType, repeating: Bool = false, flags: NSEvent.ModifierFlags = []
    ) {
      window.sendEvent(
        NSEvent.keyEvent(
          with: type, location: .zero, modifierFlags: flags,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, characters: " ", charactersIgnoringModifiers: " ", isARepeat: repeating,
          keyCode: 49)!)
    }
    func awaitCount(_ target: Int) async {
      for await value in fires where value >= target { return }
      preconditionFailure("Expected \(target) activations, got \(count)")
    }
    let button = mount()
    Task { @MainActor in
      mouse(.leftMouseDown)
      mouse(.leftMouseUp)
      await awaitCount(1)
      precondition(count == 1)
      await Task.yield()
      mouse(.leftMouseDown)
      await awaitCount(3)
      let held = count
      let repeatInterval = interval
      mouse(.leftMouseUp)
      precondition(count == held)
      mouse(.leftMouseDown)
      mouse(.leftMouseDragged, outside: true)
      mouse(.leftMouseUp, outside: true)
      precondition(count == held)
      @MainActor func focus(_ control: RepeatButton) async {
        guard let stop = control.keyView, stop.canBecomeKeyView,
          window.makeFirstResponder(stop), window.firstResponder === stop
        else { preconditionFailure("Missing Undo Tab stop") }
        await Task.yield()
      }
      await focus(button)
      space(.keyDown, flags: .control)
      space(.keyUp, flags: .control)
      precondition(count == held, "Control-Space")
      space(.keyDown)
      space(.keyDown, repeating: true)
      space(.keyUp)
      precondition(count == held + 2, "focused Space")
      onLast = { button.update(.init(title: "Undo", enabled: false)) }
      await Task.yield()
      space(.keyDown)
      space(.keyDown, repeating: true)
      precondition(count == held + 3 && button.keyView == nil)
      button.update(.init(title: "Undo", enabled: true))
      await focus(button)
      space(.keyDown, repeating: true)
      space(.keyUp)
      precondition(count == held + 3, "disabled hold resumed")
      onLast = {
        button.destroy()
        window.contentView = nil
      }
      mouse(.leftMouseDown)
      await awaitCount(held + 4)
      onLast = nil
      let next = mount()
      // Keep the pointer down through the next repeat tick measured on this button.
      try! await Task.sleep(for: repeatInterval)
      precondition(count == held + 4, "removed button repeated")
      mouse(.leftMouseUp)
      await focus(next)
      space(.keyDown, repeating: true)
      space(.keyUp)
      precondition(count == held + 4)
      space(.keyDown)
      space(.keyUp)
      precondition(count == held + 5, "new drawing")
      next.destroy()
      exit(0)
    }
    app.run()
  }
}
