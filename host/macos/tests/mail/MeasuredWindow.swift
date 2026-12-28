extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > limit { fatalError("waiting for \(label): \(text("box")), \(text("more"))") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func require(_ holds: Bool, _ label: String) {
      guard holds else { fatalError("\(label): \(text("box")), \(text("more"))") }
    }
    func answer(_ button: String, in output: String) -> String {
      let before = text(output)
      require(host.performAccessiblePress(find(button)!), button)
      until(button) { text(output) != before }
      return text(output)
    }
    func box(_ answer: String) -> NSRect {
      let parts = answer.split(separator: " ").compactMap { Double($0) }
      guard parts.count == 4 else { fatalError("no box: \(answer)") }
      return NSRect(x: parts[0], y: parts[1], width: parts[2], height: parts[3])
    }
    func near(_ a: CGFloat, _ b: CGFloat) -> Bool { abs(a - b) <= 1 }
    /// AppKit's own answer for the first line of a range, which includes the line's leading.
    func system(_ editor: NSTextView, _ start: Int, _ length: Int) -> NSRect {
      let screen = editor.firstRect(
        forCharacterRange: NSRange(location: start, length: length), actualRange: nil)
      return host.convert(window.convertFromScreen(screen), from: nil)
    }
    func check(_ got: NSRect, inLine line: NSRect, _ label: String) {
      guard near(got.minX, line.minX), near(got.width, line.width),
        got.minY >= line.minY - 1, got.maxY <= line.maxY + 1, got.height > 8
      else { fatalError("\(label): \(got), AppKit says \(line)") }
    }

    until("mount") { find("more") != nil }
    window.layoutIfNeeded()
    let field = host.views[find("line")!] as! SceneTextField
    let area = (host.views[find("note")!] as! SceneTextAreaScroll).textArea
    let idle = box(answer("two", in: "box"))
    require(window.makeFirstResponder(field), "focus")
    until("focus") { field.activeEditor != nil && macEditsSettled(host) }
    let editor = field.activeEditor!
    require(answer("past", in: "box") == "unavailable", "past the end")
    let edited = box(answer("two", in: "box"))
    check(edited, inLine: system(editor, 0, 2), "edited field")
    guard near(idle.minX, edited.minX), near(idle.minY, edited.minY),
      near(idle.width, edited.width), near(idle.height, edited.height)
    else { fatalError("an idle field answers \(idle), an edited one \(edited)") }
    let caret = box(answer("caret", in: "box"))
    require(caret.width == 0 && near(caret.minX, system(editor, 0, 3).maxX), "caret")

    // The range counts what the field shows while an input method composes.
    editor.setMarkedText(
      "にほんご", selectedRange: NSRange(location: 4, length: 0),
      replacementRange: NSRange(location: 0, length: 3))
    // A press would end the composition, and a scroll leaves it alone.
    let idleText = text("box")
    let nudge = host.views[find("nudge")!] as! NSScrollView
    nudge.contentView.scroll(to: NSPoint(x: 0, y: 10))
    until("a range of the marked text") { text("box") != idleText }
    let marked = box(text("box"))
    check(marked, inLine: system(editor, 0, 2), "marked text")
    require(editor.hasMarkedText(), "the composition goes on")
    editor.insertText("日本", replacementRange: editor.markedRange())
    until("the end of the composition") { text("line") == "日本" }

    let modern = box(answer("two", in: "box"))
    // AppKit gives an editor the older layout manager when something asks for it.
    require(editor.layoutManager != nil && editor.textLayoutManager == nil, "the older layout")
    require(answer("past", in: "box") == "unavailable", "past the end of two characters")
    let older = box(answer("two", in: "box"))
    guard near(older.minX, modern.minX), near(older.width, modern.width),
      near(older.midY, modern.midY)
    else { fatalError("the older layout answers \(older), the other one \(modern)") }

    let lines = box(answer("lines", in: "box"))
    let first = system(area, 1, 2)
    let second = system(area, 4, 2)
    guard near(lines.minX, second.minX), near(lines.maxX, max(first.maxX, second.maxX)),
      lines.minY >= first.minY - 1, lines.maxY <= second.maxY + 1, lines.height > 24
    else { fatalError("two lines: \(lines)") }
    require(answer("hidden", in: "box") == "unavailable", "a password")

    func scroller(_ expected: String) {
      until(expected) {
        host.performAccessiblePress(find("check")!) && text("more") == expected
      }
    }
    scroller("0 100 300 true")
    let scroll = host.views[find("s")!] as! NSScrollView
    scroll.contentView.scroll(to: NSPoint(x: 0, y: 60))
    scroller("60 100 300 true")
    scroll.contentView.scroll(to: NSPoint(x: 0, y: 200))
    scroller("200 100 300 false")
  }
}
