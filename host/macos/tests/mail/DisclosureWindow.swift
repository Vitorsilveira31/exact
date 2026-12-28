extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong owner")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func box(_ name: String) -> SceneControlView { host.views[find(name)!] as! SceneControlView }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > limit {
          fatalError(
            "waiting for \(label): turns \(text("turns")), focus \(window.firstResponder as Any)")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func check(_ ok: Bool, _ label: String) { if !ok { fatalError("disclosure: \(label)") } }
    func click(_ view: NSView, x: CGFloat? = nil) {
      let point = view.convert(NSPoint(x: x ?? view.bounds.midX, y: view.bounds.midY), to: nil)
      func edge(_ type: NSEvent.EventType) -> NSEvent {
        NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseDown ? 1 : 0)!
      }
      guard let hit = host.contentHit(at: point) else { fatalError("nothing at \(point)") }
      if let native = hit as? NSButton { return native.performClick(nil) }
      hit.mouseDown(with: edge(.leftMouseDown))
      hit.mouseUp(with: edge(.leftMouseUp))
    }
    func stroke(_ value: String, _ code: UInt16) {
      window.sendEvent(
        NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, characters: value, charactersIgnoringModifiers: value, isARepeat: false,
          keyCode: code)!)
    }
    // The tip of a chevron is at mid height, and its two arms start at the top and the bottom.
    func pointsRight(_ view: SceneControlView) -> Bool {
      let symbol = host.snapshot!.firstChild(view.nodeId)!
      let image = NSBitmapImageRep(cgImage: (host.views[symbol] as! SceneImageView).currentImage!)
      let rows = (0..<image.pixelsHigh).map { y in
        (0..<image.pixelsWide).map { image.colorAt(x: $0, y: y)!.alphaComponent }
      }
      let half = rows.joined().max()! / 2
      let middles = rows.compactMap { row -> Int? in
        let ink = row.indices.filter { row[$0] > half }
        return ink.isEmpty ? nil : ink.reduce(0, +) / ink.count
      }
      return middles[middles.count / 2] > middles[0]
    }
    until("mount") { find("turns") != nil }
    window.layoutIfNeeded()
    let label = box("label")
    let editor = (host.views[find("field")!] as! SceneTextAreaScroll).textArea
    func open(_ view: SceneControlView, _ value: Bool) {
      until("expanded \(value)") { view.isAccessibilityExpanded() == value }
    }
    func shown(_ name: String) -> Bool {
      host.views[find(name)!].map { !$0.isHiddenOrHasHiddenAncestor } ?? false
    }

    let expanded = #selector(NSView.isAccessibilityExpanded)
    check(label.isAccessibilitySelectorAllowed(expanded), "the summary has no expanded state")
    check(!box("flip").isAccessibilitySelectorAllowed(expanded), "a plain button has the state")
    check(box("shut").isAccessibilitySelectorAllowed(expanded), "no state on a second summary")
    check(label.accessibilityRole() == .button && !label.isAccessibilityExpanded(), "closed")
    check(label.accessibilityLabel() == "Add note", "name \(label.accessibilityLabel() ?? "")")
    check(!shown("field"), "closed content is shown")
    let row = CGFloat(host.snapshot!.node(find("above")!)!.width)
    check(abs(label.frame.width - row) < 1, "a summary \(label.frame.width) of \(row) wide")
    let cell = host.views[find("below")!]!.convert(NSPoint.zero, to: host).y
    check(
      host.snapshot!.node(find("note")!)!.height == host.snapshot!.node(find("above")!)!.height,
      "a closed note is one row high")

    // The whole summary is one control, and its first click opens the note.
    click(label, x: label.bounds.maxX - 4)
    open(label, true)
    check(text("turns") == "1" && shown("field"), "the first click")
    until("room for the content") {
      host.views[find("below")!]!.convert(NSPoint.zero, to: host).y - cell >= 60
    }
    check(window.makeFirstResponder(editor), "the note takes the focus")
    editor.insertText("Oat milk\nand bread", replacementRange: NSRange(location: 0, length: 0))
    until("preview") { text("preview") == "Oat milk\nand bread" }
    check(label.bounds.height < 60, "the preview is one line")

    // Content that closes while it has the focus returns it to the summary.
    editor.setSelectedRange(NSRange(location: 4, length: 4))
    click(label)
    open(label, false)
    check(window.firstResponder === label, "focus went to \(window.firstResponder as Any)")
    check(!shown("field"), "the note is closed")
    stroke(" ", 49)
    open(label, true)
    check(editor.string == "Oat milk\nand bread", "draft \(editor.string)")
    check(editor.selectedRange() == NSRange(location: 4, length: 4), "the selection is lost")
    check(editor.undoManager?.canUndo == true, "the undo is lost")
    check(window.firstResponder === label, "Space moved the focus")
    stroke("\r", 36)
    open(label, false)
    check(text("turns") == "4", "turns \(text("turns"))")
    check(label.accessibilityPerformPress(), "the accessible press")
    open(label, true)

    // State opens and closes it too, and focus that is elsewhere stays there.
    let other = host.views[find("other")!] as! SceneTextField
    check(window.makeFirstResponder(other), "the other field takes the focus")
    let session = window.firstResponder
    for value in [false, true, false] {
      check(host.performAccessiblePress(find("flip")!), "flip")
      open(label, value)
    }
    check(window.firstResponder === session, "closing took the focus from another field")
    check(text("turns") == "5", "state ran the action")

    // The app may keep it closed.
    click(box("shut"))
    until("refusal") { text("turns") == "15" }
    check(!box("shut").isAccessibilityExpanded() && !shown("never"), "a refused disclosure opened")

    // A control in the summary keeps its own press, and the indicator mirrors to the right.
    let terms = box("terms")
    click(host.views[find("agree")!]!)
    until("agreement") { text("agreed") == "true" }
    check(!terms.isAccessibilityExpanded(), "the checkbox opened the disclosure")
    let symbol = host.snapshot!.node(host.snapshot!.firstChild(find("terms")!)!)!
    check(CGFloat(symbol.x) > terms.bounds.midX && symbol.width == 11, "indicator at \(symbol.x)")
    check(pointsRight(box("shut")), "a closed indicator points left")
    check(!pointsRight(terms), "a closed indicator right to left points right")
    click(terms)
    open(terms, true)
    until("content") { shown("content") }

    // Two sections close together, and only the outer summary still shows.
    let deep = host.views[find("deep")!] as! SceneTextField
    check(window.makeFirstResponder(deep), "the inner field takes the focus")
    click(terms)
    open(terms, false)
    check(window.firstResponder === terms, "focus went to \(window.firstResponder as Any)")
    window.orderOut(nil)
  }
}
