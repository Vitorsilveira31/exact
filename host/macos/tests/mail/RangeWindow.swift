extension ExactMacAppDelegate {
  /// Replaces the text of ranges that a menu, the page or a selection event gave to the app.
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
          fatalError("waiting for \(label): \(text("said") ?? "-"), \(text("answer") ?? "-")")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func check(_ holds: Bool, _ label: String) { if !holds { fatalError(label) } }
    func press(_ id: String) { check(host.performAccessiblePress(find(id)!), "press \(id)") }
    var asked = 0
    func ask(_ button: String) {
      asked += 1
      press(button)
    }
    func put(_ label: String, _ answer: String) {
      press("tick")
      ask("put")
      until(label) { text("answer") == "\(asked) \(answer)" }
    }
    until("mount") { text("said") == "none" }
    window.layoutIfNeeded()
    let note = (host.views[find("note")!] as! SceneTextAreaScroll).textArea
    let second = NSRange(location: 2, length: 1)
    func keep() {
      check(window.makeFirstResponder(note), "focus the note")
      note.setSelectedRange(second)
      press("edit")
      until("kept") { text("said") == "2:3" }
    }
    func type(_ text: String, over range: NSRange) {
      note.setSelectedRange(range)
      note.insertText(text, replacementRange: range)
      until("typed \(text)") { true }
    }
    // The button in the page gives a range before the field has ever had the focus.
    press("edit")
    until("the start") { text("said") == "0:0" }
    press("rewrite")
    until("rewrite unfocused") { note.string == "生と生。" }
    press("restore")
    until("restore unfocused") { note.string == "生と生" }
    put("a write by the app before the first focus", "stale")

    keep()
    ask("check")
    until("check") { text("answer") == "\(asked) current 2:3" }

    // A picker takes the focus, and an unrelated state changes.
    check(window.makeFirstResponder(nil), "leave the note")
    put("insert", "applied 2:5")
    check(note.string == "生とせ\nい", "insert \(note.string)")
    check(window.firstResponder !== note, "the insertion took the focus")
    note.undo(nil)
    until("one undo step") { note.string == "生と生" }
    check(!note.editorUndo.canUndo, "the insertion took several undo steps")
    put("an undo ends the range", "stale")
    check(note.string == "生と生", "stale \(note.string)")

    keep()
    type("や", over: NSRange(location: 1, length: 1))
    note.setSelectedRange(second)
    put("an edit of the same length ends the range", "stale")
    check(note.string == "生や生", "same length \(note.string)")
    type("と", over: NSRange(location: 1, length: 1))
    keep()
    type("き", over: second)
    type("生", over: second)
    put("a reverted edit ends the range", "stale")
    check(note.string == "生と生", "reverted \(note.string)")

    keep()
    press("rewrite")
    until("rewrite") { note.string == "生と生。" }
    press("restore")
    until("restore") { note.string == "生と生" }
    put("a write by the app ends the range", "stale")

    // A press would finish the composition, so the late answer comes from a timer.
    keep()
    ask("later")
    let end = NSRange(location: 3, length: 0)
    note.setMarkedText(
      "せい", selectedRange: NSRange(location: 2, length: 0), replacementRange: end)
    until("a composition keeps its text") { text("answer") == "\(asked) composing" }
    check(note.hasMarkedText() && note.string == "生と生せい", "composing \(note.string)")
    note.insertText("", replacementRange: note.markedRange())
    until("canceled") { note.string == "生と生" }
    put("a composition ends the range", "stale")

    keep()
    press("lock")
    until("locked") { !note.isEditable }
    put("read-only", "readonly")
    press("lock")
    until("unlocked") { note.isEditable }
    // Another selection stays on its text.
    note.setSelectedRange(NSRange(location: 0, length: 1))
    put("insert beside a selection", "applied 2:5")
    check(note.selectedRange() == NSRange(location: 0, length: 1), "moved \(note.selectedRange())")

    press("example")
    until("example") { note.string == "今日と今日" }
    let last = NSRange(location: 4, length: 1)
    note.setSelectedRange(last)
    press("edit")
    until("last character") { text("said") == "4:5" }
    ask("outside")
    until("must contain the selection") { text("answer") == "\(asked) invalid" }
    check(note.selectedRange() == last && note.string == "今日と今日", "changed before conversion")
    ask("apply")
    until("whole word") { text("answer") == "\(asked) applied 3:6" && note.string == "今日ときょう" }
    note.undo(nil)
    until("undo conversion") { note.string == "今日と今日" }
    note.setSelectedRange(last)
    press("edit")
    ask("preview")
    until("fresh request") { text("answer") == "\(asked) current 3:5" }
    type("月", over: last)
    check(note.string == "今日と今月", "intervening edit")
    note.undo(nil)
    until("undo intervening edit") { note.string == "今日と今日" }
    ask("apply")
    until("stale after undo") { text("answer") == "\(asked) stale" && note.string == "今日と今日" }

    // Two records with the same text in one place are two fields that share one native editor.
    func word() -> SceneTextField { host.views[find("word")!] as! SceneTextField }
    let first = word()
    check(window.makeFirstResponder(first), "focus the line")
    until("the shared editor") { first.activeEditor != nil }
    let editor = first.activeEditor!
    editor.setSelectedRange(NSRange(location: 0, length: 2))
    until("selected") { text("said") == "0:2" }
    press("turn")
    until("another record") { word() !== first }
    check(word().stringValue == "生と生", "record \(word().stringValue)")
    put("another record ends the range", "stale")
    let line = word()
    guard window.makeFirstResponder(line), line.activeEditor === editor else {
      fatalError("the second field has another editor")
    }
    editor.setSelectedRange(NSRange(location: 1, length: 2))
    until("selected again") { text("said") == "1:3" }
    // The other field takes the shared editor. The range still belongs to the line.
    check(window.makeFirstResponder(note), "take the editor")
    put("a line takes no newline", "applied 1:3")
    check(line.draftText == "生せい", "line \(line.draftText)")
    check(line.activeEditor?.selectedRange() == NSRange(location: 3, length: 0), "caret")
    line.activeEditor?.undoManager?.undo()
    until("one undo step in the line") { line.draftText == "生と生" }

    editor.setSelectedRange(NSRange(location: 0, length: 1))
    until("selected once more") { text("said") == "0:1" }
    check(window.makeFirstResponder(note), "leave the line")
    press("rewrite")
    until("rewrite the line") { line.stringValue == "生と生。" }
    press("restore")
    until("restore the line") { line.stringValue == "生と生" }
    put("a write by the app to a line without the focus", "stale")
  }
}
