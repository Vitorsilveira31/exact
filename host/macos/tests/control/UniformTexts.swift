extension ExactMacAppDelegate {
  /// A text gets a view from what asks for one. A reader then hears what the page says.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    NSApp.finishLaunching()
    guard let window, let host = sessionView else { fatalError("no window") }
    func check(_ ok: Bool, _ what: String) { if !ok { fatalError(what) } }
    func node(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    func text(_ name: String) -> MacGlyphTextView? { host.views[node(name)] as? MacGlyphTextView }
    func press(_ name: String, _ type: NSEvent.EventType = .leftMouseDown, _ dx: CGFloat = 2) {
      let place = host.placement(node(name), in: host.snapshot!)
      let at = CGPoint(x: place.frame.minX + dx, y: place.frame.midY)
      let event = NSEvent.mouseEvent(
        with: type, location: place.parent.convert(at, to: nil), modifierFlags: [], timestamp: 0,
        windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
      _ = host.monitorInput(event)
      let hit = host.contentHit(at: event.locationInWindow)
      if type == .leftMouseDown {
        hit?.mouseDown(with: event)
      } else {
        hit?.mouseDragged(with: event)
      }
    }
    let deadline = Date().addingTimeInterval(8)
    while host.testIds.count < 6, Date() < deadline {
      _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
    }
    let names = ["title", "note", "row", "caption"]
    for name in names { check(text(name) == nil, "\(name) at launch") }

    press("caption")
    check(text("caption") == nil, "a control's text took its press")
    press("note")
    check(text("note") != nil && text("title") == nil, "the pressed text")
    press("note", .leftMouseDragged, 60)
    let note = text("note")!
    check(note.selectedRange?.isEmpty == false, "no selection")
    note.updateLayer()
    check(note.layer?.contents != nil, "the selection does not show")
    note.clearSelection()
    note.updateLayer()
    check(note.layer?.contents == nil, "the selection stayed")

    let scroll = host.views[node("list")] as! SceneScrollView
    scroll.revealPosition(CGPoint(x: 0, y: 40))
    // As assistive technology asks: through the system, from outside the main thread.
    window.orderBack(nil)
    nonisolated(unsafe) var said: [String] = []
    nonisolated(unsafe) var done = false
    Thread.detachNewThread {
      func value(_ element: AXUIElement, _ name: String) -> CFTypeRef? {
        var value: CFTypeRef?
        AXUIElementCopyAttributeValue(element, name as CFString, &value)
        return value
      }
      func read(_ element: AXUIElement) {
        let words = ["AXValue", "AXDescription", "AXTitle"].lazy.compactMap {
          value(element, $0) as? String
        }
        if let first = words.first(where: { !$0.isEmpty }) { said.append(first) }
        for child in value(element, "AXChildren") as? [AXUIElement] ?? [] { read(child) }
      }
      let app = AXUIElementCreateApplication(getpid())
      for window in value(app, "AXWindows") as? [AXUIElement] ?? [] {
        // The system then answers with the application itself, which has no end of children.
        if CFEqual(window, app) { fatalError("a reader needs a Mac whose screen is not locked") }
        read(window)
      }
      done = true
    }
    while !done, Date() < deadline {
      _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
    }
    let page = ["Texts", "Title", "A note to select", "Flip", "Flip"]
    check(said.starts(with: page + ["Row 0", "Row 1", "Row 2", "Row 3"]), "\(said)")
    for name in names { check(text(name) != nil, "\(name) for a reader") }
    check(scroll.contentView.scrollPosition.y == 40, "the reader scrolled the page")

    // What comes later has its view at once.
    check(host.performAccessiblePress(node("flip")), "no press")
    while host.snapshot?.text(node("title")) != "New title", Date() < deadline {
      _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
    }
    check(text("later")?.sourceText == "Later", "a new text has no view")
    window.orderOut(nil)
  }
}
