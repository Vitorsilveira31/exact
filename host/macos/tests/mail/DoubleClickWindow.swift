extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong engine")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(5)
      while !ready() {
        guard Date() < deadline else { fatalError("waiting for \(label), saw \(text("seen"))") }
        _ = RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.05))
      }
    }
    until("first frame") { host.firstFrameTime != nil && find("once") != nil }
    if !window.isKeyWindow { window.becomeKey() }
    var expected = ""
    // A background window forwards no click, so this delivers what its `sendEvent` would. AppKit
    // sends the release to the view that the click went down in. `slip` moves the pointer by three
    // points over the lower edge, which is no drag.
    func click(
      _ name: String, _ count: Int, to other: String? = nil, slip: Bool = false,
      cancel: Bool = false, hold: Bool = false, drift: CGFloat = 0,
      adding marks: String, whileDown: () -> Void = {}
    ) {
      let view = host.views[find(name)!]!
      let window = view.window!
      func middle(_ view: NSView) -> NSPoint {
        let frame = view.convert(view.bounds, to: nil)
        return NSPoint(x: frame.minX + 20, y: frame.midY)
      }
      var down = middle(view)
      var up = other.map { middle(host.views[find($0)!]!) } ?? down
      up.x += drift
      if slip {
        down.y = view.convert(view.bounds, to: nil).minY + 1
        up.y = down.y - 3
      }
      func event(_ type: NSEvent.EventType, _ point: NSPoint) -> NSEvent {
        NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime,
          windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: count,
          pressure: type == .leftMouseDown ? 0.5 : 0)!
      }
      let press = event(.leftMouseDown, down)
      let hit = host.contentHit(at: press.locationInWindow, in: window.contentView) ?? host
      let content = window === host.window
      // A text view reads the queue until the release.
      if hit is NSTextView { NSApp.postEvent(event(.leftMouseUp, up), atStart: false) }
      if !(content && host.routePointer(press, from: window)) { hit.mouseDown(with: press) }
      whileDown()
      if name == "compound" {
        let delay = exact_gesture_next_deadline(host.pointerInput.raw) - press.timestamp
        precondition(abs(delay - NSPressGestureRecognizer().minimumPressDuration) < 0.0001)
      }
      if other != nil || drift != 0 {
        let drag = event(.leftMouseDragged, up)
        if !host.routePointer(drag, from: window) { hit.mouseDragged(with: drag) }
      }
      if hold {
        let deadline = press.timestamp + NSPressGestureRecognizer().minimumPressDuration
        until("hold deadline on \(name)") {
          ProcessInfo.processInfo.systemUptime >= deadline && text("seen") == expected + marks
        }
      }
      if cancel {
        window.resignKey()
        window.becomeKey()
      } else if !(hit is NSTextView) {
        let release = event(.leftMouseUp, up)
        if !(content && host.routePointer(release, from: window)) { hit.mouseUp(with: release) }
      }
      expected += marks
      until("click \(count) on \(name) hit \(type(of: hit)), expecting \(expected)") {
        text("seen") == expected
      }
    }

    click("hold", 1, drift: 5, adding: "q")
    click("under", 2, drift: 8, adding: "n")
    click("nested", 1, drift: 20, adding: "P")
    click("nested", 1, hold: true, drift: 6, adding: "P")
    click("nested", 1, adding: "p") {
      precondition(host.pointerInput.holds.deadline >= 0)
      precondition(host.performAccessiblePress(find("card")!))
      until("held box removed") { find("nested") == nil }
      precondition(host.pointerInput.holds.deadline < 0, "timer still armed after removal")
    }
    click("compound", 1, hold: true, adding: "H")
    click("hold", 1, cancel: true, adding: "")
    click("hold", 1, hold: true, adding: "H")
    click("hold", 1, adding: "q")
    // Two separate clicks on the title each change the checkbox once.
    click("keepTitle", 1, adding: "+")
    click("keepTitle", 1, adding: "-")
    click("label", 1, adding: "+")
    click("label", 2, adding: "-y")
    // The first click selects at once, and the second one also edits.
    click("card", 1, adding: "p")
    click("card", 2, adding: "pe")
    click("card", 3, adding: "p")
    guard text("edits") == "Edits: 1" else { fatalError("wrong count \(text("edits"))") }
    for (name, press, double) in [
      ("only", "", "o"), ("tile", "c", "C"), ("tileText", "c", "C"), ("box", "", "b"),
      ("inside", "", "b"), ("inner", "i", ""), ("word", "", "w"), ("linked", "t", "T"),
      ("drawing", "", "s"), ("picture", "", "m"), ("heard", "u", "U"), ("off", "", ""),
      ("under", "", "n"), ("within", "", "a"), ("glyphs", "", "g"),
      ("swiped", "", "z"), ("child", "h", "H"),
    ] {
      click(name, 1, adding: press)
      click(name, 2, adding: press + double)
    }
    // A selectable text keeps the word that the double-click selects.
    let glyphs = host.views[find("glyphs")!] as? MacGlyphTextView
    guard glyphs?.selectedRange == 0..<8 || glyphs?.selectedRange == 9..<14 else {
      fatalError("no selected word \(String(describing: glyphs?.selectedRange))")
    }
    // A drag from one element to another is no double-click on either.
    click("box", 2, to: "word", adding: "")
    click("word", 2, to: "box", adding: "")
    click("heard", 2, slip: true, adding: "u")
    click("heard", 1, to: "box", adding: "u")
    click("heard", 1, cancel: true, adding: "u")
    // The press of the second click disables or removes the button, so nothing hears the rest.
    click("lock", 2, adding: "k")
    click("once", 2, adding: "l")
    // A keyboard or accessibility press counts no clicks.
    _ = host.performAccessiblePress(find("card")!)
    expected += "p"
    until("an accessible press") { text("seen") == expected }
    click("details", 1, adding: "")
    until("the dialog") {
      find("note").flatMap { host.views[$0]?.window }.map { $0 !== window } == true
    }
    click("note", 1, adding: "")
    click("note", 2, adding: "d")
    RunLoop.main.run(until: Date().addingTimeInterval(0.2))
    guard text("seen") == expected else { fatalError("late events: \(text("seen"))") }
  }
}
