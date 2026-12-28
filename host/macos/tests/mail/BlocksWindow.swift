extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    // A release build prints no message for a failed precondition.
    func check(_ passed: Bool, _ step: String) { if !passed { fatalError(step) } }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String? { find(name).flatMap { host.snapshot?.text($0) } }
    func until(_ step: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(8)
      // AppKit ends an undo step in the run loop, also if the app is ready at once.
      repeat {
        if Date() > limit {
          fatalError("\(step): \(text("edits") ?? "-") \(text("draft")?.debugDescription ?? "-")")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      } while !ready()
    }
    until("open") { find("draft") != nil && macEditsSettled(host) }
    window.layoutIfNeeded()
    func area(_ name: String) -> MacAreaView {
      (host.views[find(name)!] as! SceneTextAreaScroll).textArea
    }
    let editor = area("draft")
    var taps = 0
    var edits = 0
    /// Presses a button and checks the draft and how many edits reached the app.
    func press(_ name: String, _ step: String, _ expected: String, changes: Bool = true) {
      taps += 1
      if changes { edits += 1 }
      check(host.performAccessiblePress(find(name)!), step)
      until(step) { text("taps") == "\(taps)" && macEditsSettled(host) }
      until(step) { text("draft") == expected && text("edits") == "\(edits)" }
      check(editor.editSource == expected, step)
    }
    func undo(_ expected: String, _ step: String) {
      edits += 1
      editor.undo(nil)
      until(step) { text("draft") == expected && text("edits") == "\(edits)" }
    }
    func range(_ part: String) -> NSRange { (editor.string as NSString).range(of: part) }

    let review = "# Weekly review"
    let runs = "Two runs failed."
    let list = "- Buy milk\n- Call Sam"
    let start = [review, runs, list].joined(separator: "\n\n")
    window.makeFirstResponder(nil)
    editor.setSelectedRange(range("runs"))
    press("down", "a block moved in an editor without focus", start, changes: false)
    press("other", "a plain textarea took a format", start, changes: false)
    check(window.firstResponder !== area("plain"), "a refused format moved the focus")
    let short = area("short")
    short.setSelectedRange(NSRange(location: 0, length: 8))
    press("full", "a format past the limit", start, changes: false)
    check(short.editSource == "Buy milk", "the limit cut the marks of a format")
    check(window.firstResponder !== short, "a format past the limit moved the focus")

    press("bold", "bold", start.replacingOccurrences(of: "runs", with: "**runs**"))
    check(window.firstResponder === editor, "format did not focus its editor")
    check(editor.selectedRange() == range("runs"), "bold lost the selection")
    undo(start, "one undo removes the format")
    editor.setSelectedRange(range("runs"))
    press("link", "link", start.replacingOccurrences(of: "runs", with: "[runs](/plan)"))
    undo(start, "one undo removes the link")

    editor.setSelectedRange(range("runs"))
    let swapped = [review, list, runs].joined(separator: "\n\n")
    press("down", "move down", swapped)
    check(editor.selectedRange() == range("runs"), "the selection left its block")
    press("down", "the last block moved down", swapped, changes: false)
    undo(start, "one undo restores the order")
    editor.setSelectedRange(NSRange(location: range("Sam").location, length: 0))
    press("up", "a list moves whole", swapped)
    let top = [list, review, runs].joined(separator: "\n\n")
    press("up", "move to the top", top)
    press(
      "up", "the first block moved up", top,
      changes: false)

    let actions = editor.accessibilityCustomActions() ?? []
    check(actions.map(\.name) == ["Move Block Up", "Move Block Down"], "missing actions")
    check(actions[0].handler?() == false, "a refused action claimed success")
    check(actions[1].handler?() == true, "VoiceOver could not move the block")
    edits += 1
    until("VoiceOver moves the block") { text("draft") == swapped && text("edits") == "\(edits)" }
    func moves(_ field: MacAreaView) -> [NSMenuItem] {
      let menu = field.formatting?.textView?(
        field, menu: NSMenu(), for: NSEvent(), at: 0)
      return menu?.items.first { $0.title == "Move Block" }?.submenu?.items ?? []
    }
    check(moves(editor).map(\.isEnabled) == [true, true], "the context menu lost a move")
    editor.setSelectedRange(NSRange(location: 0, length: 0))
    check(moves(editor).map(\.isEnabled) == [false, true], "a dead move is enabled")
    check(moves(area("plain")).isEmpty, "a plain field offers moves")
    window.makeFirstResponder(nil)
    check(editor.accessibilityCustomActions() ?? [] == [], "an unfocused editor kept them")
    check(area("plain").accessibilityCustomActions() ?? [] == [], "a plain field has moves")

    // Each picture is one character in the editor.
    let bytes =
      "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNkYPhfDwAChwGA60e6kgAAAABJRU5ErkJggg=="
    let pictures = ["One", "Two"].map { "![\($0)](data:image/png;base64,\(bytes))" }
    let album = pictures.joined(separator: "\n\n")
    // The limit counts the Markdown of a picture.
    let board = NSPasteboard.withUniqueName()
    defer { board.releaseGlobally() }
    board.setData(Data(base64Encoded: bytes)!, forType: .png)
    short.setSelectedRange(NSRange(location: 8, length: 0))
    _ = short.readSelection(from: board, type: .png)
    check(short.editSource == "Buy milk", "a picture passed the limit")
    short.insertText(pictures[0], replacementRange: NSRange(location: 8, length: 0))
    check(short.editSource == "Buy milk![", "the Markdown of a picture passed the limit")
    window.makeFirstResponder(editor)
    let split = { [range("Two"), range("failed")].map { NSValue(range: $0) } }
    editor.setSelectedRanges(split(), affinity: .downstream, stillSelecting: false)
    press("up", "a split selection moves its block", start)
    check(editor.selectedRanges == split(), "the split selection left its block")
    undo(swapped, "one undo moves the split selection back")
    check(editor.selectedRanges == split(), "undo joined the split selection")
    editor.insertText(
      album, replacementRange: NSRange(location: 0, length: editor.textStorage!.length))
    edits += 1
    until("two pictures") { text("draft") == album && text("edits") == "\(edits)" }
    check(editor.textStorage!.length == 4, "a picture stayed text")
    editor.setSelectedRange(NSRange(location: 3, length: 0))
    press("up", "a picture moves with its block", pictures.reversed().joined(separator: "\n\n"))
    check(editor.textStorage!.length == 4, "a moved picture became text")
    undo(album, "one undo returns the pictures")
    undo(swapped, "one undo removes the pictures")

    let handle = editor.subviews.compactMap { $0 as? MacBlockHandle }.first!
    check(
      !area("plain").subviews.contains { $0 is MacBlockHandle }
        && area("plain").textContainerOrigin.x < 28, "a plain field has a gutter")
    func line(_ part: String) -> NSRect {
      let screen = editor.firstRect(forCharacterRange: range(part), actualRange: nil)
      return editor.convert(window.convertFromScreen(screen), from: nil)
    }
    func event(_ type: NSEvent.EventType, _ at: NSPoint) -> NSEvent {
      NSEvent.mouseEvent(
        with: type, location: editor.convert(at, to: nil), modifierFlags: [],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
    }
    func beside(_ part: String) -> Bool {
      !handle.isHidden && abs(handle.frame.midY - line(part).midY) < 3
        && handle.frame.minX >= 0 && handle.frame.maxX <= line(part).minX
    }
    func hover(_ at: NSPoint) {
      host.updatePointerTarget(windowPoint: editor.convert(at, to: nil))
    }
    /// Hovers a line, then moves the pressed handle to a point. Nil releases it in place.
    /// The handle stands beside the first line of the block.
    func grab(_ part: String, _ to: NSPoint?, first: String? = nil, escape: Bool = false) {
      hover(NSPoint(x: 200, y: line(part).midY))
      check(beside(first ?? part), "no handle beside \(first ?? part)")
      let start = NSPoint(x: handle.frame.midX, y: handle.frame.midY)
      check(
        editor.hitTest(editor.convert(start, to: editor.superview)) === handle,
        "the text takes the press of its handle")
      hover(start)
      check(beside(first ?? part) && host.currentCursor == .openHand, "no hand on the handle")
      if let to { NSApp.postEvent(event(.leftMouseDragged, to), atStart: false) }
      if escape {
        let key = NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
          windowNumber: window.windowNumber, context: nil, characters: "\u{1b}",
          charactersIgnoringModifiers: "\u{1b}", isARepeat: false, keyCode: 53)!
        NSApp.postEvent(key, atStart: false)
      }
      NSApp.postEvent(event(.leftMouseUp, to ?? start), atStart: false)
      handle.mouseDown(with: event(.leftMouseDown, start))
      while NSApp.nextEvent(
        matching: .leftMouseUp, until: .distantPast, inMode: .default, dequeue: true) != nil
      {}
    }
    window.makeFirstResponder(nil)
    let first = NSPoint(x: 200, y: line("Weekly").minY + 1)
    grab("runs", first, escape: true)
    grab("runs", NSPoint(x: 200, y: editor.visibleRect.maxY + 60))
    for near in [-5, 5] { grab("runs", NSPoint(x: 200, y: line("runs").midY + CGFloat(near))) }
    check(
      editor.string == swapped && window.firstResponder !== editor && text("edits") == "\(edits)",
      "a cancelled drag changed the editor")
    grab("runs", first)
    edits += 1
    let dropped = [runs, review, list].joined(separator: "\n\n")
    until("a drop moves the block") {
      text("draft") == dropped && text("edits") == "\(edits)" && macEditsSettled(host)
    }
    check(
      window.firstResponder === editor && editor.selectedRange() == range(runs),
      "the dropped block is not selected")
    undo(swapped, "one undo removes the drop")

    var menu: [String] = []
    let opened = NotificationCenter.default.addObserver(
      forName: NSMenu.didBeginTrackingNotification, object: nil, queue: nil
    ) { note in
      let shown = note.object as! NSMenu
      menu = shown.items.filter(\.isEnabled).map(\.title)
      RunLoop.main.perform(inModes: [.eventTracking]) { shown.cancelTracking() }
    }
    grab("Sam", nil, first: "Buy")
    NotificationCenter.default.removeObserver(opened)
    check(menu == ["Move Block Up", "Move Block Down"], "the handle opened \(menu)")
    check(editor.selectedRange() == range(list), "the handle did not select its block")

    let scroll = editor.enclosingScrollView!
    let height = scroll.frame.height
    scroll.frame.size.height = line("runs").minY - 8
    let above = scroll.contentView.bounds.minY
    grab("Weekly", NSPoint(x: 200, y: editor.visibleRect.maxY - 2), escape: true)
    check(scroll.contentView.bounds.minY > above, "a drag at the edge did not scroll")
    scroll.frame.size.height = height
    scroll.contentView.scroll(to: .zero)

    editor.setSelectedRange(NSRange(location: 3, length: 0))
    host.leavePointer()
    check(beside("Weekly"), "no handle at the caret")
    window.makeFirstResponder(nil)
    until("the handle stayed in an unfocused editor") { handle.isHidden }
    window.makeFirstResponder(editor)
    let none = NSRange(location: NSNotFound, length: 0)
    editor.setMarkedText(
      "ni", selectedRange: NSRange(location: 2, length: 0), replacementRange: none)
    hover(NSPoint(x: 10, y: line("Sam").midY))
    check(
      handle.isHidden && editor.hasMarkedText() && window.firstResponder === editor,
      "the pointer in the gutter ended a composition")
  }
}
