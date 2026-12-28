extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline { fatalError("waiting for \(label)") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    until("the hint") { find("hint") != nil }
    if !window.isKeyWindow { window.becomeKey() }
    guard let id = find("deck"), let field = host.views[id] as? NSTextField,
      window.makeFirstResponder(field), let editor = field.currentEditor() as? NSTextView
    else { fatalError("missing deck editor") }
    func position() -> NSRect { field.convert(field.bounds, to: nil) }
    let original = position()
    let current = NSRange(location: NSNotFound, length: 0)
    func check(_ word: String, marked: Bool) {
      until("section labels for \(word)") {
        host.snapshot?.text(id) == word && (find("hint") != nil) == word.isEmpty
          && (find("heading") != nil) == (word.count > 1)
      }
      guard editor.hasMarkedText() == marked, editor.string == word,
        field.currentEditor() === editor, host.views[id] === field
      else { fatalError("lost the editor or its marked text for \(word)") }
      let frame = position()
      guard word.count > 1 ? frame.maxY < original.maxY : frame == original else {
        fatalError("field for \(word) at \(frame), originally \(original)")
      }
    }
    for word in ["に", "にほん"] {
      editor.setMarkedText(
        word, selectedRange: NSRange(location: word.utf16.count, length: 0),
        replacementRange: current)
      check(word, marked: true)
    }
    editor.insertText("日本", replacementRange: current)
    check("日本", marked: false)
    editor.breakUndoCoalescing()
    editor.selectAll(nil)
    editor.deleteBackward(nil)
    check("", marked: false)
    editor.undoManager?.undo()
    check("日本", marked: false)
  }
}
