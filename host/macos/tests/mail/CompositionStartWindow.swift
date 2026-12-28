extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView? {
      let view = find(name).flatMap { host.views[$0] }
      return (view as? SceneTextAreaScroll)?.textArea ?? view
    }
    func page() -> String { find("log").flatMap { host.snapshot?.text($0) } ?? "no log" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline { fatalError("\(label): \(page())") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    var log = "Log:"
    func hear(_ events: String, _ label: String) {
      log += events
      until("\(label) hears \(events)") { page() == log }
      // Nothing comes twice.
      RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      if page() != log { fatalError("\(label) hears \(page())") }
    }
    func press(_ name: String) {
      guard host.performAccessiblePress(find(name)!) else { fatalError("no \(name)") }
    }
    let present = NSRange(location: NSNotFound, length: 0)
    until("mounted fields") { page() == log && view("word")?.window === window }
    if !window.isKeyWindow { window.becomeKey() }
    for name in ["word", "notes"] {
      autoreleasepool {
        guard window.makeFirstResponder(view(name)) else { fatalError("\(name) refuses the focus") }
        guard
          let editor = view(name) as? NSTextView
            ?? (view(name) as? NSTextField)?.currentEditor() as? NSTextView
        else { fatalError("\(name) did not start an edit") }
        @MainActor func mark(_ kana: String) {
          editor.setMarkedText(
            kana, selectedRange: NSRange(location: kana.utf16.count, length: 0),
            replacementRange: present)
        }
        @MainActor func edits() -> Bool {
          (view(name) as? NSTextField).map { $0.isEnabled && $0.isEditable } ?? editor.isEditable
        }
        editor.selectAll(nil)
        editor.insertText("one two", replacementRange: present)
        hear("input one two;", name)
        editor.setSelectedRange(NSRange(location: 4, length: 3))
        mark("か")
        hear("start one two|two;input one か;", "\(name) over a selection")
        mark("かな")
        hear("input one かな;", "\(name) in the same composition")
        editor.insertText("仮名", replacementRange: present)
        hear("input one 仮名;end one 仮名|仮名;", name)
        mark("x")
        hear("start one 仮名|;input one 仮名x;", "\(name) in the next composition")
        mark("")
        hear("input one 仮名;end one 仮名|;", "\(name) after a cancel")
        // An input method can convert text that is already there.
        editor.setMarkedText(
          "one", selectedRange: NSRange(location: 3, length: 0),
          replacementRange: NSRange(location: 0, length: 3))
        hear("start one 仮名|;", "\(name) over its own text")
        editor.unmarkText()
        hear("end one 仮名|one;", "\(name) after its own text")
        // The start makes the field read-only, then another time disabled. It keeps its editor.
        for (button, word) in [("hold", "Hold"), ("lock", "Lock")] {
          if window.firstResponder !== editor { fatalError("\(name) left before \(button)") }
          press(button)
          until("\(name) has \(word)") { editor.string == word }
          let (rest, last) = (word.dropLast(), word.suffix(1))
          editor.setSelectedRange(NSRange(location: 3, length: 1))
          mark("か")
          hear("start \(word)|\(last);end \(rest)か|か;", "\(name) in \(button)")
          if edits() || editor.hasMarkedText() { fatalError("\(name) still composes") }
          log = "Log:"
          press("unlock")
          // The field sends the draft that it kept.
          hear("input \(rest)か;", "\(name) after \(button)")
          if !edits() { fatalError("\(name) takes no text after \(button)") }
          press("unlock")
          until("a new log") { page() == log.prefix(4) }
          log = "Log:"
        }
      }
    }
    // The three share the window's editor, and the text area has its own.
    if #available(macOS 15.0, *) {
      for name in ["word", "plain", "word", "notes"] {
        guard window.makeFirstResponder(view(name)) else { fatalError("\(name) refuses the focus") }
        guard let editor = window.firstResponder as? NSTextView else { fatalError(name) }
        let (typing, tools) = (editor.inlinePredictionType, editor.writingToolsBehavior)
        let off = name == "word"
        if (typing == .no) != off || (tools == .none) != off {
          fatalError("\(name) has \(typing.rawValue) and \(tools.rawValue)")
        }
        // The app can change the setting while the person writes.
        for off in name == "plain" ? [true, false] : [] {
          press("help")
          until("\(name) off \(off)") {
            (editor.inlinePredictionType == .no) == off
              && (editor.writingToolsBehavior == .none) == off
          }
        }
      }
    }
    window.orderOut(nil)
  }
}
