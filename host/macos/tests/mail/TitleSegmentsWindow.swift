extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }

    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String? { find(name).flatMap { host.snapshot?.text($0) } }
    func item() -> NSToolbarItem? {
      let found = window.toolbar?.items.filter { $0.view is NSSegmentedControl } ?? []
      guard found.count <= 1 else { fatalError("\(found.count) segmented toolbar items") }
      return found.first
    }
    func strip() -> NSSegmentedControl? { item()?.view as? NSSegmentedControl }
    func menu(line: Int = #line) -> NSMenu {
      guard let menu = item()?.menuFormRepresentation?.submenu else {
        fatalError("menu at \(line)")
      }
      return menu
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(4)
      while !ready() {
        if Date() > deadline {
          fatalError(
            "waiting for \(label), toolbar \(window.toolbar?.items.map(\.label) ?? []), selected \(strip()?.selectedSegment ?? -2), panel \(text("panel") ?? "-")"
          )
        }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func check(_ condition: Bool, line: Int = #line) {
      if !condition { fatalError("title segments line \(line)") }
    }
    func press(_ name: String) {
      guard let id = find(name), host.performAccessiblePress(id) else {
        fatalError("press \(name)")
      }
    }
    func choose(_ index: Int) {
      guard let control = strip() else { fatalError("no segments to choose \(index) from") }
      control.selectedSegment = index
      check(control.sendAction(control.action, to: control.target))
    }
    func arrow(_ code: UInt16) {
      let key = code == 123 ? "\u{f702}" : "\u{f703}"
      strip()!.keyDown(
        with: NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: [.numericPad, .function], timestamp: 0,
          windowNumber: window.windowNumber, context: nil, characters: key,
          charactersIgnoringModifiers: key, isARepeat: false, keyCode: code)!)
    }
    func children(_ control: NSSegmentedControl) -> [NSAccessibilityProtocol] {
      control.cell?.accessibilityChildren() as? [NSAccessibilityProtocol] ?? []
    }

    window.setContentSize(NSSize(width: 900, height: 600))
    until("title segments") { strip()?.window === window }
    guard let control = strip() as? MacTitleSegments else { fatalError("not title segments") }
    check((0..<3).map { control.label(forSegment: $0) } == ["Deck", "Stats", "Cards"])
    check(control.selectedSegment == 0 && !control.isEnabled(forSegment: 1))
    check(window.toolbar!.centeredItemIdentifiers == [item()!.itemIdentifier])
    // The heading still names the page, and names a tab list that has no label of its own.
    check(control.cell?.accessibilityLabel() == "Kanji")
    check(control.cell?.accessibilityRole() == .tabGroup)
    check(
      children(control).map { $0.accessibilityIdentifier() } == [
        "tab-deck", "tab-stats", "tab-cards",
      ])
    check(children(control).allSatisfy { $0.accessibilitySubrole() == .tabButtonSubrole })
    // The header's own buttons stay hidden: one group is accessible.
    check(find("tab-deck").flatMap { host.views[$0] }?.isHiddenOrHasHiddenAncestor != false)
    func inlined(_ view: NSView) -> NSSegmentedControl? {
      guard !view.isHidden else { return nil }
      return view as? NSSegmentedControl ?? view.subviews.lazy.compactMap(inlined).first
    }
    guard let inline = inlined(host) else { fatalError("the page lost its own tab list") }
    check(inline.selectedSegment == 0 && !inline.isHiddenOrHasHiddenAncestor)

    choose(2)
    until("Cards") { text("panel") == "cards 0" && control.selectedSegment == 2 }
    until("trailing item") { window.toolbar!.items.last?.label == "Edit" }
    check(strip() === control && inline.selectedSegment == 0)
    // A disabled choice is passed over by the arrow keys and takes no press.
    check(window.makeFirstResponder(control))
    arrow(123)
    until("left to Deck") { text("panel") == "deck 0" && control.selectedSegment == 0 }
    until("no trailing item") { window.toolbar!.items.last?.label != "Edit" }
    check(strip() === control && window.firstResponder === control)
    arrow(124)
    until("right to Cards") { text("panel") == "cards 0" && control.selectedSegment == 2 }
    choose(1)
    check(control.selectedSegment == 2)
    press("allow")
    until("Stats enabled") { control.isEnabled(forSegment: 1) }
    // Only the app moves the selection.
    press("freeze")
    until("frozen") { true }
    choose(0)
    RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
    check(control.selectedSegment == 2 && text("panel") == "cards 0")
    press("freeze")
    // The entry of the overflow menu offers the same choices.
    check(menu().items.map(\.title) == ["Deck", "Stats", "Cards"])
    check(menu().items.map(\.state) == [.off, .off, .on])
    menu().performActionForItem(at: 1)
    until("Stats from the menu") { control.selectedSegment == 1 }
    check(menu().items.map(\.state) == [.off, .on, .off])
    choose(2)
    until("Cards again") { control.selectedSegment == 2 }

    // An open popover leaves the title bar usable. A modal dialog does not.
    press("tips")
    until("the popover") { appOpenDialogsCount(host) == 1 && macInputWindow(host) !== window }
    choose(0)
    until("Deck beside a popover") { control.selectedSegment == 0 }
    press("tips")
    until("no popover") { appOpenDialogsCount(host) == 0 }
    choose(2)
    until("Cards after a popover") { control.selectedSegment == 2 }
    press("allow")
    until("Stats disabled") { !control.isEnabled(forSegment: 1) }
    press("ask")
    until("the dialog") { macModalDialog(host) != nil }
    func availability(_ live: Bool) {
      let expected = [live, false, live]
      check((0..<3).map { control.isEnabled(forSegment: $0) } == expected)
      check(children(control).map { $0.isAccessibilityEnabled() } == expected)
      check(menu().items.map(\.isEnabled) == expected)
      check(window.toolbar!.items.last!.isEnabled == live)
    }
    availability(false)
    control.selectedSegment = 0
    control.press(0)
    control.selectedSegment = 2
    press("done")
    until("no dialog") { macModalDialog(host) == nil }
    availability(true)
    check(text("panel") == "cards 0")

    // A new name reaches the control and its entry in the overflow menu.
    press("rename")
    until("the new title") { control.cell?.accessibilityLabel() == "Kana" }
    check(item()?.menuFormRepresentation?.title == "Kana" && menu().title == "Kana")

    press("open")
    until("card") { text("front") != nil && item() == nil }
    // A menu written in the header opens from its toolbar item and takes a press.
    guard let more = window.toolbar!.items.first(where: { $0.label == "More" }) else {
      fatalError("no item for the menu")
    }
    check(NSApp.sendAction(more.action!, to: more.target, from: more))
    until("the menu") { appOpenDialogsCount(host) == 1 }
    check(find("count").flatMap { host.views[$0] }?.isHiddenOrHasHiddenAncestor == false)
    press("count")
    until("the choice") { text("panel") == "cards 1" && appOpenDialogsCount(host) == 0 }
    check(host.performNavigationBack())
    until("Back to Cards") { text("front") == nil && strip()?.selectedSegment == 2 }
    check(window.toolbar!.items.last?.label == "Edit")
    inline.selectedSegment = 1
    check(inline.sendAction(inline.action, to: inline.target))
    until("inline New") { inline.selectedSegment == 1 }
    check(strip()?.selectedSegment == 2)

    press("open")
    until("card again") { text("front") != nil }
    press("replace")
    until("study") { text("queue") == "new" && strip()?.segmentCount == 2 }
    let queue = strip()!
    check(queue !== control && queue.selectedSegment == 1)
    check(queue.cell?.accessibilityLabel() == "Review")
    check(queue.image(forSegment: 0) != nil && queue.label(forSegment: 1) == "New")
    // A tab's own name wins over the text that it shows.
    check(children(queue).map { $0.accessibilityLabel() } == ["List", "New cards"])
    check(menu().items.map(\.title) == ["List", "New"])
    press("rename-queue")
    until("the new list name") { queue.cell?.accessibilityLabel() == "Queue" }
    check(item()?.menuFormRepresentation?.title == "Queue" && menu().title == "Queue")
    choose(0)
    until("queue due") { text("queue") == "due" && queue.selectedSegment == 0 }
    // A control of a page that has gone presses nothing.
    control.selectedSegment = 0
    _ = control.sendAction(control.action, to: control.target)
    check(text("queue") == "due")
    check(host.performNavigationBack())
    until("Back past the queue") { strip()?.segmentCount == 3 && strip()?.selectedSegment == 2 }
  }
}
