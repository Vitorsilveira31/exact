extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    window.setContentSize(NSSize(width: 500, height: 500))
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func need(_ holds: Bool, _ message: String) {
      if !holds { fatalError(message) }
    }
    func view(_ name: String) -> NSView {
      guard let id = find(name), let view = host.views[id] else { fatalError("no view of \(name)") }
      return view
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError(label) }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    // Selectable text is a reader inside the view of its node.
    func element(_ name: String) -> NSView? {
      ([view(name)] + view(name).subviews).first { $0.isAccessibilityElement() }
    }
    func expect(_ name: String, _ label: String?, value: String) {
      guard let element = element(name) else { fatalError("\(name) is no element") }
      let said = element.accessibilityLabel() ?? ""
      let unnamed = element is NSTextView ? "" : "★ 4.9"
      need(said == label ?? unnamed, "\(name) is called \(said)")
      let read = element.accessibilityValue() as? String ?? "nothing"
      need(read == value, "\(name) reads \(read)")
    }
    // Whether AppKit can ask for the place of a character and for the character at a place.
    func answersRanges(_ name: String) -> Bool {
      let view = view(name)
      let frame = view.accessibilityFrame(for: NSRange(location: 2, length: 1))
      let box = window.convertToScreen(view.convert(view.bounds, to: nil))
      let range = view.accessibilityRange(for: NSPoint(x: box.minX + 2, y: box.midY))
      need(frame.isEmpty == (range.location == NSNotFound), "\(name) answers one of two queries")
      return !frame.isEmpty
    }
    // VoiceOver reads the value of a static text. A selection counts in the visible text.
    func check(_ spoken: String?) {
      expect("named", spoken, value: spoken ?? "★ 4.9")
      expect("copied", spoken, value: "★ 4.9")
      expect("bare", nil, value: "★ 4.9")
      expect("copied-bare", nil, value: "★ 4.9")
      if isMacGlyphTextView(view("named")) {
        need(answersRanges("named") == (spoken == nil), "a range in a name")
        need(answersRanges("copied") && answersRanges("bare"), "no range in a visible text")
      }
      need(element("hidden") == nil, "a hidden text is an element")
      need(view("open").accessibilityLabel() == "Open the reviews", "the button lost its name")
    }
    until("texts") { find("named") != nil && find("row0") != nil }
    check("4.9 of 5 stars")
    need(host.deliverFieldText(nodeId: find("spoken")!, value: "almost perfect"), "type")
    until("a new label") { element("named")?.accessibilityLabel() == "almost perfect" }
    check("almost perfect")
    need(host.deliverFieldText(nodeId: find("spoken")!, value: ""), "clear")
    until("no label") { element("named")?.accessibilityLabel() == "★ 4.9" }
    check(nil)

    // A reused view must not keep the name of its old row.
    expect("row0", "Row 0", value: "Row 0")
    guard let list = view("row0").enclosingScrollView as? SceneScrollView
    else { fatalError("no list around row0") }
    let reused = host.recycledViewCount
    for (row, label) in [("row39", "★ 4.9"), ("row0", "Row 0")] {
      let end = row == "row0" ? 0 : list.mainAxis().maximum
      need(scriptAppScroll(host, list.nodeId, end), "scroll to \(row)")
      need(scriptAppScrollSettle(host, list.nodeId), "settle at \(row)")
      until(row) { find(row) != nil }
      expect(row, label, value: label)
    }
    need(host.recycledViewCount > reused, "no row was reused")
  }
}
