extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong engine")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func scroll(_ name: String) -> SceneScrollView {
      host.views[find(name)!] as! SceneScrollView
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(15)
      while !ready() {
        if Date() > deadline {
          fatalError("\(label): \(text("selected")) / \(text("destination"))")
        }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func check(_ ok: Bool, _ label: String) {
      guard !ok else { return }
      let responder = String(describing: window.firstResponder)
      fatalError("\(label): \(text("selected")) / \(text("destination")), focus \(responder)")
    }
    func shows(_ row: String, in list: SceneScrollView) -> Bool {
      guard let view = find(row).flatMap({ host.views[$0] }) else { return false }
      let frame = view.convert(view.bounds, to: list.contentView)
      return list.contentView.bounds.insetBy(dx: -1, dy: -1).contains(frame)
    }
    func click(_ name: String, _ flags: NSEvent.ModifierFlags = []) {
      let row = host.views[find(name)!] as! SceneControlView
      let point = row.convert(NSPoint(x: row.bounds.midX, y: row.bounds.midY), to: nil)
      for type in [NSEvent.EventType.leftMouseDown, .leftMouseUp] {
        let event = NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: flags,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: 0)!
        if type == .leftMouseDown { row.mouseDown(with: event) } else { row.mouseUp(with: event) }
      }
    }
    func key(_ special: NSEvent.SpecialKey, _ code: UInt16, _ flags: NSEvent.ModifierFlags = []) {
      let characters = String(special.unicodeScalar)
      window.sendEvent(
        NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: flags,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, characters: characters, charactersIgnoringModifiers: characters,
          isARepeat: false, keyCode: code)!)
    }
    func down(_ flags: NSEvent.ModifierFlags = []) { key(.downArrow, 125, flags) }
    func up(_ flags: NSEvent.ModifierFlags = []) { key(.upArrow, 126, flags) }
    // What Edit > Select All sends to the first responder.
    func selectAll() -> Bool {
      window.firstResponder!.tryToPerform(#selector(NSResponder.selectAll(_:)), with: nil)
    }

    until("the rows") { find("A") != nil && find("deck-0") != nil }
    // No event loop has run. If a key is the first to ask for events, AppKit can lock up.
    _ = NSApp.nextEvent(matching: .any, until: nil, inMode: .default, dequeue: false)
    window.becomeKey()
    let (cards, decks) = (scroll("cards"), scroll("decks"))
    until("cards \(cards.frame), decks \(decks.frame)") { decks.frame.height == 144 }

    click("A")
    until("click A") { text("selected") == "A" }
    check(window.firstResponder === cards.flippedDoc, "a click focuses the list")
    down(.shift)
    until("Shift-Down leaves out B") { text("selected") == "A,C" }
    until("C is in view") { shows("C", in: cards) }
    up(.shift)
    until("Shift-Up goes back to A") { text("selected") == "A" && shows("A", in: cards) }
    down()
    until("Down") { text("selected") == "C" && shows("C", in: cards) }
    let offset = cards.contentView.bounds.minY
    check(selectAll(), "Select All has no target")
    until("Select All") { text("selected") == "A,C,D,E" }
    check(cards.contentView.bounds.minY == offset, "Select All scrolled")
    up(.shift)
    until("Shift-Up after Select All") { text("selected") == "A,C,D" }

    // The search field keeps its keys, also after the list had the focus.
    let search = macFocusTargetView(host.views[find("search")!]!)
    check(window.makeFirstResponder(search), "the search field")
    guard let editor = window.firstResponder as? NSTextView else { fatalError("no editor") }
    check(selectAll() && editor.selectedRange().length == 5, "Select All in the search field")
    down()
    RunLoop.main.run(until: Date().addingTimeInterval(0.3))
    check(text("selected") == "A,C,D", "Down in the search field")

    // Tab goes from the field to each list, and out of the second one.
    key(.tab, 48)
    check(window.firstResponder === cards.flippedDoc, "Tab to the cards")
    key(.tab, 48)
    check(window.firstResponder === decks.flippedDoc, "Tab to the decks")
    key(.tab, 48)
    check(window.firstResponder !== decks.flippedDoc, "Tab out of the decks")
    check(window.makeFirstResponder(decks), "the decks")

    // One optional key is a single selection.
    down()
    until("the first deck") { text("destination") == "0" }
    for deck in 1...5 {
      down(deck == 3 ? .shift : [])
      until("deck \(deck)") {
        text("destination") == "\(deck)" && shows("deck-\(deck)", in: decks)
      }
    }
    check(selectAll(), "Select All with a single selection")
    let selected = { (deck: Int) in
      (host.views[find("deck-\(deck)")!] as! SceneControlView).isAccessibilitySelected()
    }
    check(selected(5) && !selected(4), "the selected state of deck 5")
    click("deck-4", .shift)
    until("Shift-click") { text("destination") == "4" && selected(4) && !selected(5) }
    // The app hears each key first, at the list that has the focus. It prevents Option-Up, which
    // would go to the first deck.
    check(text("heard") == "decks ArrowDown", "the app heard \(text("heard"))")
    up(.option)
    down()
    until("Down after a prevented key") { text("destination") == "5" }
    click("deck-4")
    until("deck 4 again") { text("destination") == "4" }
    // The other keys of a table only scroll.
    key(.end, 119)
    until("End") { shows("deck-39", in: decks) }
    key(.home, 115)
    until("Home") { shows("deck-0", in: decks) }
    key(.pageDown, 121)
    until("Page Down") { !shows("deck-0", in: decks) && !shows("deck-39", in: decks) }
    check(text("destination") == "4", "Page Down selected")
    key(.home, 115)
    until("Home") { shows("deck-0", in: decks) }
    up()
    until("Up from a deck that is out of view") {
      text("destination") == "3" && shows("deck-3", in: decks)
    }
    click("deck-3", .command)
    until("Command-click clears") { text("destination") == "-" }

    // Without a selection a row opens, and its list has no keys. The other list stays a stop.
    func toggle(_ expected: String) {
      _ = host.performAccessiblePress(find("toggle")!)
      until("the button") { text("selected") == expected }
    }
    func tab(to list: SceneScrollView, _ label: String) {
      check(window.makeFirstResponder(search), "the search field again")
      key(.tab, 48)
      check(window.firstResponder === list.flippedDoc, label)
    }
    let command = #selector(NSResponder.selectAll(_:))
    check(window.makeFirstResponder(cards), "the cards")
    toggle("off")
    check(!cards.flippedDoc.responds(to: command), "Select All without a selection")
    key(.tab, 48)
    check(window.firstResponder === decks.flippedDoc, "Tab from the cards without a selection")
    click("C")
    until("click C without a selection") { text("heard") == "open C" }
    check(window.firstResponder === decks.flippedDoc, "a row that opens took the focus")
    tab(to: decks, "Tab stops at the cards without a selection")
    toggle("")
    tab(to: cards, "Tab passes the cards with a selection")
    check(cards.flippedDoc.responds(to: command), "Select All with a selection")
    // A list without a row has nothing to select.
    for left in [nil, "A"] {
      _ = host.performAccessiblePress(find("empty")!)
      until("the rows") { ["A", "C"].contains { find($0) != nil } == (left != nil) }
      tab(to: left == nil ? decks : cards, "Tab with \(left ?? "no row")")
    }
  }
}
