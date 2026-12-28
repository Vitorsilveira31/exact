extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("no window") }
    func check(_ ok: Bool, _ step: String) { if !ok { fatalError(step) } }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func until(_ step: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(5)
      repeat {
        if Date() > limit {
          let view = find("draft").flatMap { host.views[$0] as? SceneTextAreaScroll }?.textArea
          fatalError(
            "\(step) \(String(describing: view?.subviews)) \(String(describing: view?.string))")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.03))
      } while !ready()
    }
    until("open") { find("draft") != nil && macEditsSettled(host) }
    let id = find("draft")!
    let editor = (host.views[id] as! SceneTextAreaScroll).textArea
    // AppKit tracks a button only while its window is ordered.
    window.orderBack(nil)
    defer { window.orderOut(nil) }
    let original = editor.string
    let selected = (original as NSString).range(of: "Book")
    _ = window.makeFirstResponder(nil)
    let responder = window.firstResponder
    editor.setSelectedRange(selected)
    func boxes() -> [NSButton] {
      window.layoutIfNeeded()
      return (editor.accessibilityChildren() ?? []).compactMap { $0 as? NSButton }
        .filter { $0.accessibilityRole() == .checkBox }.sorted { $0.frame.minY < $1.frame.minY }
    }
    until("missing task checkboxes") { boxes().count == 2 }
    let first = boxes()[0]
    check(first.frame.height >= 24 && first.state == .off && boxes()[1].state == .on, "task states")
    check(
      first.accessibilityValue() as? Bool == false
        && boxes()[1].accessibilityValue() as? Bool == true, "spoken states")
    check(
      first.accessibilityLabel() == "Send the notes to everyone who came to the meeting",
      "task name")
    check(
      boxes()[1].accessibilityLabel() == "Book the rooms",
      "task label includes markup or continuation")
    check(first.frame.maxY <= boxes()[1].frame.minY, "adjacent task targets overlap")
    let screen = editor.firstRect(
      forCharacterRange: (original as NSString).range(of: "Send"), actualRange: nil)
    let word = editor.convert(window.convertFromScreen(screen), from: nil)
    func hit(_ x: CGFloat) -> NSView? {
      editor.hitTest(editor.convert(NSPoint(x: x, y: word.midY), to: editor.superview))
    }
    let end = editor.firstRect(
      forCharacterRange: (original as NSString).range(of: "meeting"), actualRange: nil)
    let last = editor.convert(window.convertFromScreen(end), from: nil)
    check(last.minY > word.minY && first.frame.maxY <= last.midY, "box covers a wrapped line")
    let ink =
      editor.textStorage?.attribute(
        .foregroundColor, at: (original as NSString).range(of: "[ ]").location, effectiveRange: nil)
      as? NSColor
    check(ink == .clear, "task source visible")
    check(hit(word.midX) === editor, "box covers the words")
    check(hit(word.minX - 2) === first, "gutter misses the box")
    func press(_ box: NSButton) {
      let point = box.convert(NSPoint(x: box.bounds.maxX - 2, y: box.bounds.midY), to: nil)
      func event(_ type: NSEvent.EventType) -> NSEvent {
        NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
      }
      NSApp.postEvent(event(.leftMouseUp), atStart: true)
      check(host.contentHit(at: point) === box, "window misses checkbox")
      window.sendEvent(event(.leftMouseDown))
      if let up = window.nextEvent(
        matching: .leftMouseUp, until: .distantPast, inMode: .eventTracking, dequeue: true)
      {
        window.sendEvent(up)
      }
    }
    let checked = original.replacingOccurrences(of: "[ ]", with: "[x]")
    func ticked() -> Bool {
      editor.string == checked && editor.selectedRange() == selected
        && window.firstResponder === responder
    }
    // Disconnect the action to reproduce a box that draws but cannot edit.
    let action = first.action
    first.action = nil
    press(first)
    check(!ticked(), "the test accepted a disconnected checkbox")
    first.action = action
    press(first)
    check(
      ticked(),
      "press made \(editor.string.debugDescription) with \(editor.selectedRange()), focus held \(window.firstResponder === responder)"
    )
    func delivered(_ count: Int, _ text: String) -> Bool {
      host.snapshot?.text(id) == text && host.snapshot?.text(find("edits")!) == "\(count)"
        && macEditsSettled(host)
    }
    until("one input") { delivered(1, checked) && boxes().first?.state == .on }
    check(window.makeFirstResponder(editor), "focus for undo")
    editor.undo(nil)
    until("one undo") { delivered(2, original) && boxes().first?.state == .off }
    check(editor.selectedRange() == selected, "undo moved the selection")
    check(boxes()[1].accessibilityPerformPress(), "VoiceOver press")
    until("clear the capital X") {
      delivered(3, original.replacingOccurrences(of: "[X]", with: "[ ]"))
    }
    check(window.firstResponder === editor && editor.selectedRange() == selected, "focused press")
    editor.undo(nil)
    until("undo restores the capital X") { delivered(4, original) && boxes().last?.state == .on }
    editor.isEditable = false
    check(!boxes()[0].accessibilityPerformPress() && editor.string == original, "read-only task")
    editor.isEditable = true
    editor.setSelectedRange(NSRange(location: 2, length: 0))
    editor.setMarkedText(
      "字", selectedRange: NSRange(location: 1, length: 0),
      replacementRange: NSRange(location: NSNotFound, length: 0))
    let composed = editor.string
    let mark = editor.markedRange()
    until("task follows marked text") {
      editor.tasks.last?.prefix.location == (composed as NSString).range(of: "- [X]").location
        && boxes().count == 2
    }
    check(
      editor.hasMarkedText() && editor.markedRange() == mark, "composition ended before the press")
    check(boxes()[1].isEnabled, "checkbox stayed disabled")
    press(boxes()[1])
    check(
      editor.string == composed.replacingOccurrences(of: "[X]", with: "[ ]")
        && editor.hasMarkedText() && editor.markedRange() == mark,
      "press on \(composed.debugDescription) made \(editor.string.debugDescription), mark \(mark) became \(editor.markedRange())"
    )
    editor.setMarkedText(
      "文字", selectedRange: NSRange(location: 2, length: 0), replacementRange: mark)
    check(editor.markedRange() == NSRange(location: mark.location, length: 2), "lost candidate")
  }
}
