extension ExactMacAppDelegate {
  /// Asks fields for a range and reads what the app hears.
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
        if Date() > limit { fatalError("waiting for \(label): \(text("answer") ?? "-")") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func check(_ holds: Bool, _ label: String) { if !holds { fatalError(label) } }
    func press(_ id: String) { check(host.performAccessiblePress(find(id)!), "press \(id)") }
    var asked = 0
    /// `then` runs after the request and, in a direct session, before its answer.
    func ask(_ button: String, _ answer: String, _ label: String, then change: () -> Void = {}) {
      asked += 1
      press(button)
      change()
      until(label) { text("answer") == "\(asked) \(answer)" }
    }
    let gone = "unavailable -1 -1"
    until("mount") { text("answer") == "none" }
    window.layoutIfNeeded()
    let note = (host.views[find("note")!] as! SceneTextAreaScroll).textArea
    let line = host.views[find("line")!] as! SceneTextField
    check(window.makeFirstResponder(note), "focus the note")
    until("focused") { true }

    ask("word", "selected 1 2", "the word")
    check(note.selectedRange() == NSRange(location: 1, length: 1), "word \(note.selectedRange())")
    ask("word", "selected 1 2", "the same word")
    let changes = text("changes")
    check(changes != "changes 0", "the first request changed nothing")
    ask("word", "selected 1 2", "the same word again")
    check(text("changes") == changes, "the same range changed: \(text("changes") ?? "-")")
    ask("rest", "selected 1 3", "an end past the text")
    until("another change") { text("changes") != changes }
    ask("missing", gone, "a missing field")
    // A field without the focus keeps the range for its next editor.
    ask("part", "selected 1 2", "a line without the focus")

    ask("word", gone, "a hidden note", then: { note.enclosingScrollView!.isHidden = true })
    note.enclosingScrollView!.isHidden = false
    ask("part", gone, "a hidden line", then: { line.isHidden = true })
    line.isHidden = false
    check(window.makeFirstResponder(note), "focus the note again")

    let mark = {
      note.setMarkedText(
        "せい", selectedRange: NSRange(location: 2, length: 0),
        replacementRange: NSRange(location: 3, length: 0))
    }
    func cancel() {
      note.insertText("", replacementRange: note.markedRange())
      until("canceled") { note.string == "A猫B" && !note.hasMarkedText() }
    }
    ask("word", "composing -1 -1", "a composition that starts before the answer", then: mark)
    cancel()
    // A press would finish the composition, so the request comes from a timer.
    asked += 1
    press("later")
    mark()
    until("marked text") { text("answer") == "\(asked) composing -1 -1" }
    check(note.hasMarkedText() && note.string == "A猫Bせい", "composing \(note.string)")
    cancel()

    press("lock")
    until("locked") { !note.isEditable }
    ask("word", gone, "a disabled note")
    press("lock")
    until("unlocked") { note.isEditable }
    ask("cover", gone, "a note behind a dialog")
    press("done")
    until("closed") { appOpenDialogsCount(host) == 0 }
    ask("word", "selected 1 2", "the word after the dialog")
  }
}
