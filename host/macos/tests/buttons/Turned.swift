extension ExactMacAppDelegate {
  /// A language that changes while the app runs turns the open page and keeps what the reader
  /// was doing in it.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    func check(_ passed: Bool, _ message: String) {
      if !passed { fatalError(message) }
    }
    func view(_ name: String) -> NSView {
      guard let id = host.testIds.first(where: { $0.value == name })?.key,
        let view = host.views[id]
      else { fatalError("missing \(name)") }
      return view
    }
    func turn() {
      check(view("turn").accessibilityPerformPress(), "Turn takes no press")
      window.layoutIfNeeded()
    }
    /// Whether the page starts at the right: its first button and the words in its field.
    func rightToLeft() -> Bool {
      let (row, page) = (view("row-9"), view("page"))
      let place = row.convert(row.bounds, to: page)
      let field = view("name") as! SceneTextField
      // An editor shows the new side; its field takes it over when the edit ends.
      let words = field.currentEditor()?.alignment ?? field.alignment
      let ends = (place.maxX == page.bounds.maxX, words == .right)
      check(ends.0 == ends.1, "the button and the field disagree: \(place) \(words.rawValue)")
      return ends.0
    }
    /// Types into a field, selects a word and turns the page. Says whether the field still has
    /// the focus, the words and the selection.
    func keeps(_ name: String) -> Bool {
      guard let field = view(name) as? SceneTextField, window.makeFirstResponder(field),
        let editor = field.activeEditor
      else { fatalError("\(name) takes no focus") }
      editor.insertText("one two", replacementRange: NSRange(location: 0, length: 3))
      editor.setSelectedRange(NSRange(location: 4, length: 3))
      turn()
      guard let now = view(name) as? SceneTextField, let kept = now.activeEditor else {
        return false
      }
      return kept === window.firstResponder && kept.string == "one two"
        && kept.selectedRange() == NSRange(location: 4, length: 3)
    }
    let page = view("page") as! NSScrollView
    page.contentView.scroll(to: CGPoint(x: 0, y: 330))
    page.reflectScrolledClipView(page.contentView)
    let top = view("row-9").convert(CGPoint.zero, to: page).y

    check(!rightToLeft(), "the page opens from left to right")
    check(keeps("name"), "the field lost its focus, its words or its selection")
    check(rightToLeft(), "the page did not turn")
    // Typing goes on where it was.
    (view("name") as! SceneTextField).activeEditor!.insertText(
      "more", replacementRange: NSRange(location: 4, length: 3))
    check((view("name") as! SceneTextField).stringValue == "one more", "typing stopped")
    turn()
    check(!rightToLeft(), "the page did not turn back")
    check(page.contentView.bounds.minY == 330, "the page scrolled: \(page.contentView.bounds)")
    check(view("row-9").convert(CGPoint.zero, to: page).y == top, "a row moved")
    // The app mounts this field again with each direction, so the same check fails for it.
    check(!keeps("draft"), "a new field passes as the old one")
    check((view("name") as! SceneTextField).currentEditor() == nil, "the first field still edits")
    check(rightToLeft(), "the field did not turn after its edit")
  }
}
