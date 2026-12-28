import ObjectiveC

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong engine")
    }
    // The window server takes a drag over, so count the drags that reach AppKit.
    var drags = 0
    let drag = class_getInstanceMethod(NSWindow.self, #selector(NSWindow.performDrag(with:)))!
    let count: @convention(block) (NSWindow, NSEvent) -> Void = { moved, _ in
      guard moved === window else { fatalError("moved another window") }
      drags += 1
    }
    method_setImplementation(drag, imp_implementationWithBlock(count))

    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(5)
      while !ready() {
        guard Date() < deadline else { fatalError("waiting for \(label), saw \(text("seen"))") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    until("first frame") { host.firstFrameTime != nil && find("lines") != nil }
    if !window.isKeyWindow { window.becomeKey() }
    window.layoutIfNeeded()

    var expected = ""
    // A row that draws nothing has no view, so ask the scene for its place.
    func place(_ name: String) -> NSRect {
      guard let id = find(name), let scene = host.snapshot else { fatalError("no \(name)") }
      let placement = host.placement(id, in: scene)
      return placement.parent.convert(placement.frame, to: nil)
    }
    func hit(_ name: String, _ x: CGFloat = 20) -> (NSView, NSPoint) {
      let frame = place(name)
      let point = NSPoint(x: frame.minX + x, y: frame.midY)
      return (host.contentHit(at: point) ?? host, point)
    }
    // A background window forwards no click, so this delivers what its `sendEvent` would.
    func press(
      _ name: String, x: CGFloat = 20, clicks: Int = 1, moves: Bool, adding marks: String = ""
    ) {
      let (hit, point) = hit(name, x)
      func event(_ type: NSEvent.EventType) -> NSEvent {
        NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: clicks, pressure: type == .leftMouseDown ? 1 : 0
        )!
      }
      let before = drags
      // A native control reads the queue until the release.
      let tracks = hit is NSControl || hit is NSTextView
      if tracks { NSApp.postEvent(event(.leftMouseUp), atStart: false) }
      if !host.routePointer(event(.leftMouseDown), from: window) {
        hit.mouseDown(with: event(.leftMouseDown))
      }
      if !tracks, !host.routePointer(event(.leftMouseUp), from: window) {
        hit.mouseUp(with: event(.leftMouseUp))
      }
      while NSApp.nextEvent(matching: .leftMouseUp, until: nil, inMode: .default, dequeue: true)
        != nil
      {}
      guard drags - before == (moves ? 1 : 0) else {
        fatalError("\(name) moved the window \(drags - before) times, hit \(hit) at \(point)")
      }
      expected += marks
      until("\(name), hit \(type(of: hit)) at \(point), expecting \(expected)") {
        text("seen") == expected
      }
    }

    // Outside the region a press is the page's own.
    press("library", x: 250, moves: false, adding: "m")
    for name in ["gap", "title", "balanced", "handle", "lines"] { press(name, moves: true) }
    press("controls", x: place("controls").width - 10, moves: true)

    press("play", moves: false, adding: "rmp")
    press("next", moves: false)
    let part = hit("volume").0
    guard sequence(first: part, next: \.superview).contains(where: { $0 is NSSlider }) else {
      fatalError("a press beside the slider, on \(part)")
    }
    press("volume", moves: false)
    press("gain", moves: false)
    press("knob", moves: false, adding: "krm")
    for name in ["note", "words"] { press(name, moves: false) }
    // The region hears a press that does not move the window.
    for name in ["focusable", "wave", "card", "twice"] { press(name, moves: false, adding: "rm") }
    press("twice", clicks: 2, moves: false, adding: "rmd")
    // A double-click on the region moves the window twice and is no `dblclick`.
    press("gap", clicks: 2, moves: true)
    press("label", x: 190, moves: false, adding: "rm")

    // A scroll bar takes the press that lands on it.
    guard let lines = find("lines").flatMap({ host.views[$0] }) as? SceneScrollView,
      let bar = lines.verticalScroller, macMovesWindow(bar) == false
    else { fatalError("a scroll bar moves the window") }

    // The click that activates a window also starts its drag, as in a title bar.
    for (name, takes) in [("gap", true), ("play", true), ("library", false), ("wave", false)] {
      guard hit(name).0.acceptsFirstMouse(for: nil) == takes else {
        fatalError("\(name) and the first click")
      }
    }
    // AppKit asks a view in the title bar the same question.
    for (name, moves) in [("gap", true), ("play", false), ("wave", false), ("handle", true)] {
      guard hit(name).0.mouseDownCanMoveWindow == moves else {
        fatalError("\(name) in a title bar")
      }
    }

    press("hold", moves: false, adding: "rm")
    until("the held region") { hit("gap").0.mouseDownCanMoveWindow == false }
    press("gap", moves: false, adding: "rm")
    press("handle", moves: true)
    press("hold", moves: false, adding: "rm")
    until("the free region") { hit("gap").0.mouseDownCanMoveWindow }
    press("gap", moves: true)
  }
}
