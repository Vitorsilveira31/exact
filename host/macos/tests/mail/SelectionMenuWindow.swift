extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String? { find(name).flatMap { host.snapshot?.text($0) } }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(8)
      while !ready() || !macEditsSettled(host) {
        if Date() > limit {
          fatalError(
            "waiting for \(label): \(["asked", "reading", "quoted"].map { text($0) ?? "-" })")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func check(_ holds: Bool, _ label: String) { if !holds { fatalError(label) } }
    func press(_ id: String) { check(host.performAccessiblePress(find(id)!), "press \(id)") }
    func menu(_ editor: NSTextView) -> NSMenu {
      let glyphs = editor.firstRect(
        forCharacterRange: editor.selectedRange(), actualRange: nil)
      let event = NSEvent.mouseEvent(
        with: .rightMouseDown,
        location: window.convertPoint(fromScreen: NSPoint(x: glyphs.midX, y: glyphs.midY)),
        modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime,
        windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1
      )!
      guard let menu = editor.menu(for: event) else { fatalError("no menu") }
      menu.update()
      return menu
    }
    func choose(_ item: NSMenuItem) {
      check(NSApp.sendAction(item.action!, to: item.target, from: item), "send \(item.title)")
    }
    func settle() {
      var sampled = false
      DispatchQueue.main.async { sampled = true }
      until("queued work") { sampled }
    }
    until("mount") { text("asked") == "asked 0 0:0" }
    window.layoutIfNeeded()
    let word = host.views[find("word")!] as! SceneTextField
    let other = host.views[find("other")!] as! SceneTextField
    let note = (host.views[find("note")!] as! SceneTextAreaScroll).textArea

    // "Edit Reading" has a button in the page. "Quote" and "Look Up" have only their menu items.
    func node(_ name: String) -> ExactSceneNode { host.snapshot!.node(find(name)!)! }
    for name in ["quote", "lookup"] {
      check(node(name).width == 0 && node(name).height == 0, "\(name) has a box")
    }
    check(node("other").y == node("note").y + node("note").height + 8, "a gap for the button")
    host.rebuildKeyViewLoopIfNeeded()
    check(word.nextKeyView === host.views[find("ask")!], "Tab to the button in the page")
    check(note.nextKeyView === other, "Tab past the menu item")
    var names = [String]()
    func visit(_ elements: [Any]) {
      for case let element as NSAccessibilityProtocol in elements {
        names += [element.accessibilityLabel(), element.accessibilityTitle()].compactMap { $0 }
        visit(element.accessibilityChildren() ?? [])
      }
    }
    visit(host.accessibilityChildren() ?? [])
    check(names.contains("Edit Reading"), "elements \(names)")
    check(!names.contains("Quote") && !names.contains("Look Up"), "elements \(names)")

    let first = NSRange(location: 0, length: 1)
    let second = NSRange(location: 2, length: 1)
    guard window.makeFirstResponder(word), let editor = word.activeEditor else {
      fatalError("no shared editor")
    }
    editor.setSelectedRange(first)
    until("first occurrence") { text("asked") == "asked 0 0:1" }
    let old = menu(editor).item(withTitle: "Edit Reading")!
    editor.setSelectedRange(second)
    until("second occurrence") { text("asked") == "asked 0 2:3" }
    let shown = menu(editor)
    guard shown.items.filter({ $0.title == "Edit Reading" }).count == 1,
      shown.items.contains(where: { $0.action == #selector(NSText.copy(_:)) }),
      let ask = shown.item(withTitle: "Edit Reading"), ask.isEnabled
    else { fatalError("menu \(shown.items.map(\.title))") }

    // An action of an earlier selection, text or field cannot run.
    choose(old)
    editor.string = "生と字"
    editor.setSelectedRange(second)
    choose(ask)
    editor.string = "生と生"
    editor.setMarkedText(
      "せい", selectedRange: NSRange(location: 2, length: 0), replacementRange: second)
    check(menu(editor).item(withTitle: "Edit Reading") == nil, "composition")
    choose(ask)
    editor.insertText("生", replacementRange: editor.markedRange())
    until("conversion") { text("asked") == "asked 0 3:3" }
    check(window.makeFirstResponder(other) && other.activeEditor === editor, "take the editor")
    editor.setSelectedRange(second)
    check(menu(editor).item(withTitle: "Edit Reading") == nil, "another field")
    choose(ask)
    check(window.makeFirstResponder(word) && word.activeEditor === editor, "return the editor")
    editor.setSelectedRange(second)
    settle()
    until("no stale action ran") { text("asked") == "asked 0 2:3" }
    choose(ask)
    until("asked for the second occurrence") { text("asked") == "asked 1 2:3" }
    check(word.activeEditor === editor && editor.selectedRange() == second, "moved selection")

    // The text and range still match, and only the reading is newer.
    press("change")
    press("save")
    until("kept the newer reading") { text("reading") == "reading き stale" }
    choose(menu(editor).item(withTitle: "Edit Reading")!)
    until("asked again") { text("asked") == "asked 2 2:3" }
    press("save")
    until("saved the current prompt") { text("reading") == "reading せい 2:3" }
    press("lock")
    until("locked") { menu(editor).item(withTitle: "Edit Reading")?.isEnabled == false }
    press("lock")
    until("unlocked") { menu(editor).item(withTitle: "Edit Reading")?.isEnabled == true }

    check(window.makeFirstResponder(note), "focus the note")
    note.setSelectedRange(NSRange(location: 4, length: 3))
    until("note selection") { text("quoted") == "quoted 0 4:7" }
    let quote = menu(note)
    let titles = quote.items.map(\.title)
    guard titles.filter({ $0 == "Quote" }).count == 1, titles.contains("Format"),
      !titles.contains("Edit Reading"), !titles.contains("Hidden")
    else { fatalError("note menu \(titles)") }
    choose(quote.item(withTitle: "Quote")!)
    until("quoted") { text("quoted") == "quoted 1 4:7" && text("asked") == "asked 2 2:3" }
    let chord = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: [.command, .shift],
      timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
      context: nil, characters: "Y", charactersIgnoringModifiers: "Y", isARepeat: false,
      keyCode: 16)!
    if !window.isKeyWindow { window.becomeKey() }
    check(window.performKeyEquivalent(with: chord), "⇧⌘Y")
    until("quoted by its shortcut") { text("quoted") == "quoted 2 4:7" }

    // The app leaves "Define" out of the menu while the selection passes the first word. The field
    // keeps its focus and its Undo history.
    let defineChord = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: [.command, .shift],
      timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
      context: nil, characters: "D", charactersIgnoringModifiers: "D", isARepeat: false,
      keyCode: 2)!
    func defines(_ selection: NSRange) -> [NSMenuItem] {
      note.setSelectedRange(selection)
      until("selection \(selection)") {
        text("quoted") == "quoted 2 \(selection.location):\(NSMaxRange(selection))"
      }
      return menu(note).items.filter { $0.title == "Define" }
    }
    let inside = NSRange(location: 0, length: 3)
    let across = NSRange(location: 0, length: 5)
    let typed = NSRange(location: 7, length: 0)
    note.insertText("!", replacementRange: typed)
    until("typed") { note.string == "one two!" }
    check(defines(inside).count == 1, "the action inside the word")
    let offered = defines(inside)[0]
    check(defines(across).isEmpty, "the action across the boundary")
    check(menu(note).item(withTitle: "Quote") != nil, "the other action across the boundary")
    choose(offered)
    check(!window.performKeyEquivalent(with: defineChord), "the shortcut of an absent action")
    settle()
    check(text("defined") == "defined 0", "an absent action ran")
    check(defines(inside).count == 1, "the action returns once")
    check(node("define").width == 0 && node("define").height == 0, "the action has a box")
    check(window.performKeyEquivalent(with: defineChord), "⇧⌘D")
    until("defined by its shortcut") { text("defined") == "defined 1" }
    choose(defines(inside)[0])
    until("defined") { text("defined") == "defined 2" }
    check(
      window.firstResponder === note && host.views[find("note")!] === note.enclosingScrollView,
      "the field was replaced")
    note.undoManager!.undo()
    until("undone") { note.string == "one two" }
    note.setSelectedRange(NSRange(location: 4, length: 3))
    until("note selection again") { text("quoted") == "quoted 2 4:7" }

    // A split selection, an editor that left the page and a disabled editor have no action.
    let stale = quote.item(withTitle: "Quote")!
    let last = note.selectedRange()
    note.selectedRanges = [NSRange(location: 0, length: 3), last].map(NSValue.init(range:))
    check(note.selectedRanges.count == 2, "split selection")
    check(menu(note).item(withTitle: "Quote") == nil, "split selection menu")
    choose(stale)
    note.setSelectedRange(last)
    let id = find("note")!
    let scroll = host.views.removeValue(forKey: id)
    choose(stale)
    host.views[id] = scroll
    func disabled() -> Bool { host.snapshot!.node(id)!.flags & SceneFlag.disabled != 0 }
    press("close")
    until("disabled") { disabled() }
    check(window.firstResponder === note && note.selectedRange() == last, "disabled editor")
    choose(stale)
    settle()
    press("close")
    until("enabled") { !disabled() && text("quoted") == "quoted 2 4:7" }

    // The press commits this draft, and the app's handler answers by moving the selection.
    check(window.makeFirstResponder(other), "focus the draft")
    editor.insertText("字", replacementRange: second)
    editor.setSelectedRange(second)
    choose(menu(editor).item(withTitle: "Look Up")!)
    until("moved selection") { other.activeEditor?.selectedRange() == first }
    settle()
    until("no action on another selection") { text("quoted") == "quoted 2 4:7" }
    choose(menu(editor).item(withTitle: "Look Up")!)
    until("looked up") { text("quoted") == "quoted 3 4:7" }

    check(window.makeFirstResponder(note), "return to the note")
    note.setSelectedRange(NSRange(location: 0, length: 0))
    check(menu(note).item(withTitle: "Quote") == nil, "caret")
  }
}
