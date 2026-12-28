@main struct CheckAnswers {
  @MainActor static func main() throws {
    guard #available(macOS 26.1, *) else { return }
    _ = NSApplication.shared
    let window = NSWindow(
      contentRect: NSRect(x: 0, y: 0, width: 320, height: 180), styleMask: [.titled],
      backing: .buffered, defer: false)
    var measured = CGSize.zero
    var edits = [String]()
    let events = ExactNativeEvents(
      emit: { _, value in edits.append(value) }, onIntrinsicSize: { measured = $0 })
    let widget = AnswerField(events: events)
    let field = widget.view as! NSTextField
    window.contentView!.addSubview(field)
    window.makeKeyAndOrderFront(nil)
    defer {
      widget.destroy()
      window.orderOut(nil)
    }
    func update(_ value: String, _ shape: String, request: Int = 0) throws {
      try widget.setProps([
        "value": value, "shape": shape, "placeholder": "Answer", "request": String(request),
      ])
    }
    field.setFrameSize(NSSize(width: 240, height: 0))
    for size in [NSControl.ControlSize.small, .regular, .large] {
      field.controlSize = size
      field.font = .systemFont(ofSize: NSFont.systemFontSize(for: size))
      for (name, shape) in [
        ("automatic", NSControl.BorderShape.automatic), ("capsule", .capsule),
        ("rounded-rectangle", .roundedRectangle),
      ] {
        try update("7", name)
        precondition(field.borderShape == shape && field.placeholderString == "Answer")
        window.contentView!.layoutSubtreeIfNeeded()
        precondition(
          measured.width == field.bounds.width
            && measured.height == field.intrinsicContentSize.height)
        field.setFrameSize(measured)
        precondition(window.makeFirstResponder(field))
        let editor = field.currentEditor() as! NSTextView
        let range = NSRange(location: 1, length: 0)
        editor.setSelectedRange(range)
        let box = editor.convert(editor.visibleRect, to: field)
        precondition(box.minX > 0 && box.maxX < field.bounds.width)
        try update("7", "automatic")
        precondition(field.currentEditor() === editor && editor.selectedRange() == range)
      }
    }
    precondition(edits.isEmpty)
    let editor = field.currentEditor() as! NSTextView
    editor.insertText("8", replacementRange: NSRange(location: 1, length: 0))
    editor.insertText("9", replacementRange: NSRange(location: 2, length: 0))
    precondition(edits.count == 2 && edits[0].contains("78") && edits[1].contains("789"))
    editor.insertText("0", replacementRange: NSRange(location: 3, length: 0))
    editor.deleteBackward(nil)
    let selection = NSRange(location: 1, length: 1)
    editor.setSelectedRange(selection)
    for echo in ["7", "78", "789", "7890", "789"] {
      try update(echo, "capsule")
      precondition(editor.string == "789" && editor.selectedRange() == selection)
    }
    editor.setMarkedText(
      "漢", selectedRange: NSRange(location: 1, length: 0), replacementRange: selection)
    try update("789", "automatic")
    precondition(editor.hasMarkedText() && edits.count == 4)
    editor.insertText("字", replacementRange: editor.markedRange())
    try update("789", "rounded-rectangle")
    precondition(editor.string == "7字9" && edits.count == 5)
    try update("reset", "capsule")
    precondition(editor.string == "reset" && edits.count == 5)
    editor.setMarkedText(
      "草", selectedRange: NSRange(location: 1, length: 0), replacementRange: selection)
    try update("7", "capsule")
    precondition(!editor.hasMarkedText() && editor.string == "7" && edits.count == 5)
    editor.insertText("8", replacementRange: NSRange(location: 1, length: 0))
    try update("7", "capsule", request: 1)
    precondition(editor.string == "7" && edits.count == 6 && field.currentEditor() === editor)
    editor.insertText("9", replacementRange: NSRange(location: 1, length: 0))
    precondition(window.makeFirstResponder(nil))
    precondition(field.stringValue == "7" && edits.count == 7)
    var history = Edits()
    for n in 0..<1000 { history.sent(String(n)) }
    precondition(history.accept("0", request: 0))
  }
}
