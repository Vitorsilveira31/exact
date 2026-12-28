private final class TabletSample: NSEvent {
  var sampleType = NSEvent.EventType.leftMouseDown
  var point = NSPoint.zero
  var number = 0
  override var type: NSEvent.EventType { sampleType }
  override var windowNumber: Int { number }
  override var window: NSWindow? { nil }
  override var locationInWindow: NSPoint { point }
  override var pressure: Float { 0.5 }
  override var timestamp: TimeInterval { 1 }
  override var clickCount: Int { 1 }
  override var modifierFlags: NSEvent.ModifierFlags { [] }
  override var subtype: NSEvent.EventSubtype { .tabletPoint }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func seen() -> String? { find("seen").flatMap { host.snapshot?.text($0) } }
    func expect(_ value: String) {
      let deadline = Date().addingTimeInterval(5)
      while seen() != value {
        guard Date() < deadline else { fatalError("expected \(value), got \(seen() ?? "nil")") }
        RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    if !window.isKeyWindow { window.becomeKey() }
    expect("")
    var surface = host.views[find("save")!]!
    func mouse(_ type: NSEvent.EventType, _ x: Int, _ y: Int) {
      let p = surface.convert(NSPoint(x: x, y: y), to: nil)
      let event = NSEvent.mouseEvent(
        with: type, location: p, modifierFlags: [.capsLock],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, eventNumber: 1, clickCount: 1, pressure: 0)!
      switch type {
      case .mouseMoved: host.mouseMoved(with: event)
      case .rightMouseDown: host.rightMouseDown(with: event)
      default: window.sendEvent(event)
      }
    }
    mouse(.leftMouseDown, 20, 20)
    expect("down mouse icon true 1x1 0,0 true false")
    mouse(.leftMouseDragged, 25, 22)
    mouse(.leftMouseDragged, 28, 24)
    expect("move mouse save true 1x1 8,4 true false")
    mouse(.leftMouseUp, 30, 21)
    expect("up mouse save true 1x1 2,-3 true false")
    mouse(.leftMouseDown, 20, 20)
    mouse(.leftMouseUp, 20, 20)
    expect("icon [mouse] false true false")

    mouse(.rightMouseDown, 20, 20)
    expect("menu mouse icon false 1x1 0,0 true false")
    let tablet = TabletSample()
    tablet.point = surface.convert(NSPoint(x: 20, y: 20), to: nil)
    tablet.number = window.windowNumber
    precondition(host.routePointer(tablet, from: window))
    expect("down pen icon true 1x1 0,0 false false")
    tablet.sampleType = .leftMouseUp
    precondition(host.routePointer(tablet, from: window))
    expect("icon [pen] false false false")

    func key(_ text: String, _ code: UInt16, _ flags: NSEvent.ModifierFlags = [], up: Bool = false)
    {
      let event = NSEvent.keyEvent(
        with: up ? .keyUp : .keyDown, location: .zero, modifierFlags: flags,
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, characters: text, charactersIgnoringModifiers: text, isARepeat: false,
        keyCode: code)!
      if text == "b" && !up {
        let payload = macKeyboardPayload(host.macKeyFocus, find("query")!, event, composing: false)
        precondition(payload.hasPrefix("b\n"))
      }
      if up { NSApp.sendEvent(event) } else { window.sendEvent(event) }
    }
    precondition(window.makeFirstResponder(surface))
    key("\r", 36)
    expect("save [] false false false")
    precondition(window.makeFirstResponder(host.views[find("query")!]))
    key("A", 0, [.capsLock])
    expect("A query true true false")
    key("b", 11, [.numericPad])
    expect("b query false false false")
    precondition(window.makeFirstResponder(host.views[find("anonymous")!]))
    key("b", 11, up: true)
    expect("released b [query]")
    key("c", 8)
    expect("c  false false false")

    surface = host.views[find("pad")!]!
    mouse(.leftMouseDown, 20, 20)
    mouse(.leftMouseDragged, 28, 24)
    expect("drag mouse pad true 1x1 8,4 true false")
    mouse(.leftMouseUp, 30, 21)
    expect("end mouse pad true 1x1 2,-3 true false")
    mouse(.leftMouseDown, 20, 20)
    mouse(.leftMouseDragged, 28, 24)
    expect("drag mouse pad true 1x1 8,4 true false")
    precondition(host.pointerInput.end(host))
    expect("cancel mouse pad true 1x1 0,0 true false")
    mouse(.mouseMoved, 10, 10)
    expect("drag mouse pad true 1x1 0,0 true false")
    mouse(.mouseMoved, 15, 20)
    expect("drag mouse pad true 1x1 5,10 true false")
    mouse(.mouseMoved, 180, 10)
    mouse(.mouseMoved, 55, 20)
    expect("drag mouse pad true 1x1 0,0 true false")
    mouse(.mouseMoved, 57, 21)
    expect("drag mouse pad true 1x1 2,1 true false")
    mouse(.mouseMoved, 61, 25)
    host.leavePointer()
    mouse(.mouseMoved, 25, 15)
    expect("drag mouse pad true 1x1 0,0 true false")
    for leave in [{ mouse(.mouseMoved, 180, 10) }, { host.leavePointer() }] {
      mouse(.mouseMoved, 25, 15)
      expect("drag mouse pad true 1x1 0,0 true false")
      mouse(.mouseMoved, 30, 20)
      expect("drag mouse pad true 1x1 5,5 true false")
      mouse(.mouseMoved, 40, 20)
      leave()
      RunLoop.main.run(until: Date().addingTimeInterval(0.1))
      // A move that waited for the display would report 10,0.
      expect("drag mouse pad true 1x1 5,5 true false")
    }

    // A group that paints nothing still gets a view when it listens, so its point is local.
    guard host.views[find("group")!] != nil else { fatalError("a listening group has no view") }
    surface = host.views[find("first")!]!
    mouse(.rightMouseDown, 20, 20)
    expect("menu mouse first false 1x1 0,0 true false")
    // The group hears the release after its child. It names the child and moves as far.
    mouse(.leftMouseDown, 20, 20)
    mouse(.leftMouseUp, 22, 21)
    expect("lift mouse first true 1x1 2,1 true false")
  }
}
