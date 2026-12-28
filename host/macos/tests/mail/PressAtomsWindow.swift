/// Presses the pills of texts and fields where the pointer finds them, and with the keyboard.
extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    // A release build drops the message of a failed precondition.
    var failures: [String] = []
    func check(_ holds: Bool, _ claim: @autoclosure () -> String, line: UInt = #line) {
      if !holds { failures.append("line \(line): \(claim())") }
    }
    func settle(_ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(5)
      while !ready(), Date() < limit {
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func view(_ name: String) -> NSView? {
      host.testIds.first { $0.value == name }.flatMap { host.views[$0.key] }
    }
    func shown(_ name: String) -> String { (view(name) as? SceneTextView)?.label?.text ?? "" }
    func area(_ name: String) -> SceneTextAreaView {
      (view(name) as! SceneTextAreaScroll).textArea
    }
    func controls(_ name: String) -> [MacAtomControl] {
      let text = (view(name) as? SceneTextAreaScroll)?.textArea ?? view(name)!
      text.layoutSubtreeIfNeeded()
      return MacAtomControl.of(text)
    }
    /// How many pills assistive technology finds in a text.
    func spoken(_ name: String) -> Int {
      let owner = (view(name) as? SceneTextAreaScroll)?.textArea ?? view(name)!
      let children = (owner.accessibilityChildren() ?? []).map { $0 as AnyObject }
      return controls(name).filter { pill in
        let element = NSAccessibility.unignoredDescendant(of: pill) as AnyObject
        return children.contains { $0 === element }
      }.count
    }
    settle { view("rowed") != nil }
    // AppKit's button tracks a click only in an ordered window.
    window.orderBack(nil)
    defer { window.orderOut(nil) }
    window.layoutIfNeeded()
    window.displayIfNeeded()

    /// Clicks a pill in the middle and waits for the app's words.
    func press(
      _ name: String, _ index: Int, _ words: String, _ keys: NSEvent.ModifierFlags = [],
      line: UInt = #line
    ) {
      let found = controls(name)
      guard found.indices.contains(index) else {
        return check(false, "\(name) has \(found.count) pills to press", line: line)
      }
      let control = found[index]
      let center = NSPoint(x: control.bounds.midX, y: control.bounds.midY)
      let point = control.convert(center, to: nil)
      check(host.contentHit(at: point) === control, "\(name) \(index) is not hit", line: line)
      func event(_ type: NSEvent.EventType) -> NSEvent {
        NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: keys,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
      }
      // AppKit can finish tracking inside mouseDown or on the next window event.
      NSApp.postEvent(event(.leftMouseUp), atStart: true)
      window.sendEvent(event(.leftMouseDown))
      if let up = window.nextEvent(
        matching: .leftMouseUp, until: .distantPast, inMode: .eventTracking, dequeue: true)
      {
        window.sendEvent(up)
      }
      settle { shown("said") == words }
      check(shown("said") == words, "\(name) \(index) said \(shown("said"))", line: line)
    }

    for name in ["read", "select"] {
      let found = controls(name)
      check(
        found.map { $0.accessibilityLabel() } == ["Sam from work", "guide"],
        "\(name) names \(found.map { $0.accessibilityLabel() ?? "" })")
      check(found.map { $0.accessibilityRole() } == [.button, .link], "\(name) has other roles")
      check(found.allSatisfy { $0.frame.width > 20 && $0.frame.height > 10 }, "\(name) is thin")
      check(spoken(name) == 2, "\(name) has \(spoken(name)) elements for its pills")
    }
    check(spoken("field") == 2, "field has \(spoken("field")) elements for its pills")
    check(controls("quiet").isEmpty, "a text without the action has a pill to press")
    press("read", 0, "who [Sam](who:1) who:1 3 15 bare")
    press("read", 1, "page [guide](page:a) page:a 20 35 shift", .shift)
    press("cut", 0, "who [Kim](who:2) who:2 3 15 bare")
    let reader = MacParagraph.reader(view("select") as! SceneTextView)!
    reader.setSelectedRange(NSRange(location: 0, length: 2))
    press("select", 0, "who [Sam](who:1) who:1 3 15 bare")
    press("select", 1, "page [guide](page:a) page:a 20 35 bare")
    check(reader.selectedRange() == NSRange(location: 0, length: 2), "a press selects")
    // The place is one in the part's own text.
    press("whole", 0, "who [Kim](who:2) who:2 7 19 bare")
    press("only", 0, "who [Sam](who:1) who:1 0 12 bare")
    press("inrow", 0, "who [Kim](who:2) who:2 9 21 bare")
    check(shown("rowed") == "0", "a press on a pill presses its row")
    check(controls("cutselect").count == 1, "\(controls("cutselect").count) pills in a cut text")
    press("cutselect", 0, "who [Kim](who:2) who:2 3 15 bare")

    // Two equal pills stay two, and a text without pills has none to press.
    for (count, pills) in [("1", 2), ("2", 0)] {
      _ = view("row")!.accessibilityPerformPress()
      settle { shown("rowed") == count }
      check(shown("rowed") == count, "the row counts \(shown("rowed"))")
      check(controls("late").count == pills, "\(controls("late").count) pills after \(count)")
      if pills > 0 { press("late", 1, "who [Sam](who:1) who:1 12 24 bare") }
    }

    // A row's view shows another row after a scroll.
    settle { view("row0") != nil }
    press("row0", 0, "who [Sam](who:1) who:1 9 21 bare")
    let scroll = view("rows") as? NSScrollView ?? view("rows")!.enclosingScrollView!
    scroll.contentView.scroll(to: NSPoint(x: 0, y: 24 * 30))
    scroll.reflectScrolledClipView(scroll.contentView)
    settle { view("row30") != nil && view("row0") == nil }
    for index in 28..<34 where view("row\(index)") != nil {
      let found = controls("row\(index)").count
      check(found == (index + 1) % 2, "row \(index) has \(found) pills to press")
    }
    press("row30", 0, "who [Sam](who:1) who:1 10 22 bare")

    // The keyboard reaches the pills of a text, and Space presses one.
    host.rebuildKeyViewLoopIfNeeded()
    let first = controls("read")[0]
    check(window.makeFirstResponder(first), "a pill refuses the focus")
    window.selectNextKeyView(nil)
    check(window.firstResponder === controls("read")[1], "Tab goes to \(window.firstResponder!)")
    window.selectNextKeyView(nil)
    check(window.firstResponder === controls("select")[0], "Tab leaves \(window.firstResponder!)")
    let keys: [(Int, String, UInt16, String)] = [
      (0, " ", 49, "who [Sam](who:1) who:1 3 15 bare"),
      (1, "\r", 36, "page [guide](page:a) page:a 20 35 bare"),
      (0, "\r", 36, "who [Sam](who:1) who:1 3 15 bare"),
      // Space presses no link.
      (1, " ", 49, "who [Sam](who:1) who:1 3 15 bare"),
    ]
    for (index, characters, code, words) in keys {
      _ = window.makeFirstResponder(controls("read")[index])
      window.sendEvent(
        NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
          windowNumber: window.windowNumber, context: nil, characters: characters,
          charactersIgnoringModifiers: characters, isARepeat: false, keyCode: code)!)
      settle { shown("said") == words }
      check(shown("said") == words, "key \(code) on \(index) said \(shown("said"))")
    }

    // A press leaves the caret of a field and the focus of the window where they are.
    let field = area("field")
    check(controls("field").map { $0.accessibilityLabel() } == ["Sam from work", "Kim"], "names")
    let focus = window.firstResponder
    field.setSelectedRange(NSRange(location: 2, length: 0))
    press("field", 0, "who [Sam](who:1) who:1 4 16 bare")
    check(window.firstResponder === focus, "a press moves the focus")
    check(field.selectedRange() == NSRange(location: 2, length: 0), "a press moves the caret")
    _ = window.makeFirstResponder(field)
    field.setSelectedRange(NSRange(location: 0, length: 0))
    field.insertText("Please ", replacementRange: field.selectedRange())
    press("field", 0, "who [Sam](who:1) who:1 11 23 bare")
    check(window.firstResponder === field, "a press takes the focus of its field")
    check(field.selectedRange() == NSRange(location: 7, length: 0), "a press after an edit")
    field.scrollRangeToVisible(NSRange(location: field.string.utf16.count, length: 0))
    press("field", 1, "who [Kim](who:2) who:2 55 67 bare")
    press("plain", 0, "at @ann 0 4 bare")
    field.setSelectedRange(NSRange(location: 0, length: 0))
    let none = NSRange(location: NSNotFound, length: 0)
    field.setMarkedText("n", selectedRange: NSRange(location: 1, length: 0), replacementRange: none)
    check(controls("field").isEmpty, "a pill to press while a text is composed")
    field.unmarkText()
    check(controls("field").count == 2, "\(controls("field").count) pills after a composition")
    // A pill can be all of a field's text.
    field.insertText(
      "[Sam](who:1)", replacementRange: NSRange(location: 0, length: field.string.utf16.count))
    press("field", 0, "who [Sam](who:1) who:1 0 12 bare")
    if !failures.isEmpty { fatalError(failures.joined(separator: "\n")) }
  }
}
