/// The two names of each pair differ at their ends only. One view draws them all.
@MainActor func checkMiddleEllipsis(in window: NSWindow) {
  let view = SceneTextView(frame: .zero)
  window.contentView!.addSubview(view)
  defer { view.removeFromSuperview() }
  func draw(_ text: String, _ size: CGFloat, _ width: CGFloat, keepsEnd: Bool) -> Data {
    view.frame = NSRect(x: 0, y: 0, width: width, height: 30)
    view.configure(
      text: text, font: .systemFont(ofSize: size), lightInk: 0x0000_00ff, darkInk: 0x0000_00ff,
      hasInk: true, alignment: .natural, decoration: 0, spacing: 0, lineHeight: nil, clamp: 0,
      ellipsis: true, keepsEnd: keepsEnd, whitespace: SceneKernelWhiteSpace.nowrap.rawValue)
    view.updateLayer()
    precondition(view.accessibilityValue() as? String == text)
    return (view.layer!.contents as! CGImage).dataProvider!.data! as Data
  }
  let address = "https://example.org/courses/2026/autumn/materials/lesson-0"
  for (first, second) in [
    (address + "1.pdf", address + "2.pdf"),
    (
      "Holiday 👩‍👩‍👧‍👦 photos from the mountains 🏔️ and lakes 1.jpeg",
      "Holiday 👩‍👩‍👧‍👦 photos from the mountains 🏔️ and lakes 2.jpeg"
    ),
    (
      "תיקיית מסמכים ארוכה מאוד מאוד לשיעור הראשון.pdf",
      "תיקיית מסמכים ארוכה מאוד מאוד לשיעור השלישי.pdf"
    ),
  ] {
    for (size, width): (CGFloat, CGFloat) in [(16, 280), (16, 200), (22, 280), (22, 200)] {
      precondition(
        draw(first, size, width, keepsEnd: false) == draw(second, size, width, keepsEnd: false))
      if draw(first, size, width, keepsEnd: true) == draw(second, size, width, keepsEnd: true) {
        fatalError("the ending of \(first) is hidden at \(size) in \(width)")
      }
    }
    precondition(draw(first, 16, 900, keepsEnd: true) == draw(first, 16, 900, keepsEnd: false))
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func find(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    func text(_ name: String) -> String { host.snapshot!.text(find(name)) }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > limit { fatalError("waiting for \(label)") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    until("mount") { host.testIds.values.contains("clicks") }
    window.alphaValue = 0
    window.makeKeyAndOrderFront(nil)
    window.becomeKey()
    window.layoutIfNeeded()
    // A browser gives 14 px text 14 px above the baseline and 3 below. A shorter box cuts the tails.
    let small = host.views[find("small")]!.frame.height
    precondition(small == 17, "14 px text is \(small) high")
    // Selectable text opens the system menu after its action.
    var titles: [String] = []
    let token = NotificationCenter.default.addObserver(
      forName: NSMenu.didBeginTrackingNotification, object: nil, queue: nil
    ) { note in
      MainActor.assumeIsolated {
        let menu = note.object as! NSMenu
        titles = menu.items.map(\.title)
        CFRunLoopPerformBlock(CFRunLoopGetMain(), RunLoop.Mode.eventTracking.rawValue as CFString) {
          menu.cancelTracking()
        }
      }
    }
    defer { NotificationCenter.default.removeObserver(token) }
    var clicks = 0
    func expect(_ record: String, _ place: String, _ click: () -> Void) {
      clicks += 1
      click()
      until(place) { text("clicks") == String(clicks) }
      precondition(text("record") == record, "\(place): \(text("record")), not \(record)")
    }
    func press(
      _ name: String, _ x: CGFloat, _ y: CGFloat, _ record: String, control: Bool = false
    ) {
      let view = host.views[find(name)]!
      expect(record, "\(name) at \(x)") {
        window.sendEvent(
          NSEvent.mouseEvent(
            with: control ? .leftMouseDown : .rightMouseDown,
            location: view.convert(NSPoint(x: x, y: y), to: nil),
            modifierFlags: control ? .control : [], timestamp: ProcessInfo.processInfo.systemUptime,
            windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: 1,
            pressure: 1)!)
      }
    }
    let font = NSFont.systemFont(ofSize: 20)
    func width(_ text: String) -> CGFloat {
      NSAttributedString(string: text, attributes: [.font: font]).size().width
    }
    let sample = "生の👨‍👩‍👧é"
    for name in ["plain", "reader"] {
      var before = ""
      for character in sample {
        let left = width(before)
        let advance = width(before + String(character)) - left
        let start = before.utf16.count
        before.append(character)
        for part in [0.2, 0.8] {
          press(name, left + advance * part, 12, "\(start) \(before.utf16.count)")
        }
      }
    }
    // The first letter from right to left is at the right edge.
    press("hebrew", width("מים") - width("מ") * 0.2, 12, "0 1")
    press("hebrew", width("ם") * 0.2, 12, "2 3")
    for name in ["wrapped", "folded"] {
      press(name, 3, 15, "0 1")
      press(name, 3, 45, "6 7")
      // The space at which the line wraps is not on it.
      press(name, width("alpha") + 2, 15, "-1 -1")
    }
    press("clipped", width("one ") + 2, 12, "4 5")
    press("clipped", width("one two t") + 6, 12, "-1 -1")
    checkMiddleEllipsis(in: window)
    let address = text("middle")
    let last = address.utf16.count - 1
    for name in ["middle", "address"] {
      press(name, 200 - width("f") / 2, 12, "\(last) \(last + 1)")
      // Both views draw the ellipsis here, and it is no letter of the text.
      press(name, 103, 12, "-1 -1")
    }
    expect("-1 -1", "a menu without a pointer") {
      _ = host.triggerContextMenu(for: find("plain"), at: .zero)
    }
    let shown = host.views[find("sentence")]!
    let second = width("🍵生の声を") + width("生") / 2
    if isMacGlyphTextView(shown) {
      shown.selectAll(nil)
      let selected = shapedSelection(shown)
      for control in [true, false] {
        press("sentence", second, 12, "6 7", control: control)
        precondition(selected != nil && shapedSelection(shown) == selected)
      }
      return
    }
    // The content box cuts the line, and the padding shows none of it.
    press("cut", 50, 12, "5 6")
    press("cut", 80, 12, "-1 -1")
    // The selectable line has all of the address to copy.
    let reader = MacParagraph.reader(host.views[find("address")] as! SceneTextView)!
    precondition(reader.string == address)
    let sentence = MacParagraph.reader(shown as! SceneTextView)!
    let board = NSPasteboard.withUniqueName()
    defer { board.releaseGlobally() }
    precondition(window.makeFirstResponder(sentence))
    for (character, offset) in [("生", 2), ("声", 4)] {
      let selected = NSRange(location: offset, length: 1)
      sentence.setSelectedRange(selected)
      for control in [true, false] {
        titles = []
        press("sentence", second, 12, "6 7", control: control)
        precondition(sentence.selectedRange() == selected, "kept \(character)")
        precondition(titles.contains { $0.hasPrefix("Look Up") && $0.contains(character) })
        board.declareTypes(sentence.writablePasteboardTypes, owner: nil)
        precondition(sentence.writeSelection(to: board, types: sentence.writablePasteboardTypes))
        precondition(board.string(forType: .string) == character)
      }
    }
    // The menu selects the clicked word where nothing is selected, and moves that selection.
    sentence.setSelectedRange(NSRange(location: 0, length: 0))
    press("sentence", second, 12, "6 7")
    let word = sentence.selectedRange()
    precondition(NSLocationInRange(6, word))
    press("sentence", 3, 12, "0 2")
    precondition(sentence.selectedRange() != word)
    // The person can select the menu's word too, and then it stays.
    let own = sentence.selectedRange()
    sentence.setSelectedRange(NSRange(location: 0, length: 0))
    sentence.setSelectedRange(own)
    press("sentence", second, 12, "6 7")
    precondition(sentence.selectedRange() == own)
  }
}
