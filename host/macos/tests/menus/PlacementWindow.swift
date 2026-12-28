extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, let bar = NSApp.mainMenu,
      let handler = host.menuHostStorage as? MacMenuHost
    else { fatalError("missing app") }
    window.becomeKey()
    func menu(_ title: String) -> NSMenu {
      bar.items.first { $0.submenu?.title == title }!.submenu!
    }
    func node(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    func shows(_ name: String, _ expected: String, _ step: String) {
      let now = host.snapshot!.text(node(name))
      guard now == expected else { fatalError("\(step): \(now) instead of \(expected)") }
    }
    func called(_ expected: String, _ step: String) { shows("called", expected, step) }
    func choose(_ item: NSMenuItem) {
      precondition(NSApp.sendAction(item.action!, to: item.target, from: item))
    }
    func type(_ value: String, _ flags: NSEvent.ModifierFlags, _ code: UInt16) -> Bool {
      window.performKeyEquivalent(with: key(value, flags, code))
    }
    func key(_ value: String, _ flags: NSEvent.ModifierFlags, _ code: UInt16) -> NSEvent {
      NSEvent.keyEvent(
        with: .keyDown, location: .zero, modifierFlags: flags, timestamp: 0,
        windowNumber: window.windowNumber, context: nil, characters: value,
        charactersIgnoringModifiers: value, isARepeat: false, keyCode: code)!
    }
    let (edit, view) = (menu("Edit"), menu("View"))
    let link = edit.item(withTitle: "Copy Link")!
    let clean = edit.item(withTitle: "Copy Clean Link")!
    let place = view.item(withTitle: "Place")!
    let plain = view.item(withTitle: "Place Plain")!
    // An open menu shows one row for two such neighbours, also when neither has a key, and both rows
    // when only one has it.
    func folds(_ base: NSMenuItem, _ other: NSMenuItem) -> Bool {
      other.isAlternate && base.menu!.index(of: other) == base.menu!.index(of: base) + 1
        && other.keyEquivalent == base.keyEquivalent
        && other.keyEquivalentModifierMask == base.keyEquivalentModifierMask.union(.option)
    }
    guard !link.isAlternate, folds(link, clean), folds(place, plain) else {
      fatalError("a menu lists both commands: \(edit.items) \(view.items)")
    }

    // Observe the rows AppKit presents while it tracks the menu. Its items array always has both.
    var expected = [link, clean, link]
    let limit = Date().addingTimeInterval(15)
    let observe: @MainActor () -> Void = {
      let visible = (edit.accessibilityVisibleChildren() ?? []).compactMap { $0 as? NSMenuItem }
      let pair = visible.filter { $0 === link || $0 === clean }
      guard Date() < limit else { fatalError("Option left the menu showing \(pair)") }
      guard pair.count == 1, pair.first === expected.first else { return }
      expected.removeFirst()
      guard let next = expected.first else {
        edit.cancelTracking()
        return
      }
      NSApp.postEvent(
        NSEvent.keyEvent(
          with: .flagsChanged, location: .zero, modifierFlags: next === clean ? .option : [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, characters: "", charactersIgnoringModifiers: "", isARepeat: false,
          keyCode: 58)!, atStart: true)
    }
    let timer = Timer(timeInterval: 0.05, repeats: true) { _ in
      MainActor.assumeIsolated { observe() }
    }
    RunLoop.main.add(timer, forMode: .eventTracking)
    edit.popUp(positioning: nil, at: NSPoint(x: 100, y: 100), in: nil)
    timer.invalidate()
    precondition(expected.isEmpty)

    precondition(type("C", [.command, .shift], 8))
    called("-L", "⇧⌘C")
    precondition(type("C", [.command, .shift, .option], 8))
    called("-LC", "⌥⇧⌘C")
    choose(clean)
    called("-LCC", "choosing the second command")

    // One command can be unavailable without the other.
    precondition(host.performAccessiblePress(node("lock")))
    edit.update()
    guard !link.isEnabled, !handler.validateMenuItem(link), clean.isEnabled,
      handler.validateMenuItem(clean), folds(link, clean)
    else { fatalError("the first command took the second one with it") }
    choose(link)
    _ = type("C", [.command, .shift], 8)
    called("-LCC", "a disabled command")
    precondition(type("C", [.command, .shift, .option], 8))
    called("-LCCC", "⌥⇧⌘C beside a disabled command")

    guard place.keyEquivalent.isEmpty, folds(place, plain), plain.isEnabled else {
      fatalError("Paste reclaimed its key and split the pair")
    }
    precondition(type("v", [.command, .option], 9))
    called("-LCCCQ", "the alternate of a disabled command beside Paste")
    precondition(host.performAccessiblePress(node("lock")))

    // An editor owns ⌘V but not ⌥⌘V.
    let field = host.views[node("note")] as! NSTextField
    precondition(window.makeFirstResponder(field))
    guard place.keyEquivalent.isEmpty, folds(place, plain) else {
      fatalError("the menu lists both commands while the field has the focus")
    }
    precondition(type("v", [.command, .option], 9))
    called("-LCCCQQ", "⌥⌘V in a field")
    precondition(window.makeFirstResponder(host))
    guard place.keyEquivalent == "v", plain.keyEquivalent == "v", folds(place, plain) else {
      fatalError("the commands did not get their keys back")
    }

    // `only` gives the button's place to its menu item.
    precondition(host.performAccessiblePress(node("lock")))
    let grow = view.item(withTitle: "Increase Text Size")!
    guard !grow.isEnabled, !handler.validateMenuItem(grow) else {
      fatalError("a command in an inert group is available")
    }
    precondition(host.performAccessiblePress(node("lock")))
    guard view.items.filter({ $0.title == grow.title }).count == 1, grow.isEnabled,
      handler.validateMenuItem(grow), grow.keyEquivalent == "+",
      grow.keyEquivalentModifierMask == .command
    else { fatalError("the command without a button is not available") }
    func height(_ name: String) -> Float { host.snapshot!.node(node(name))!.height }
    guard height("with") > 0, height("with") == height("without") else {
      fatalError("the button takes room: \(height("with")), \(height("without"))")
    }
    func labels(_ element: Any) -> [String] {
      guard let element = element as? NSAccessibilityProtocol else { return [] }
      return [element.accessibilityLabel() ?? ""]
        + (element.accessibilityChildren() ?? []).flatMap(labels)
    }
    let spoken = labels(host)
    guard spoken.contains("Lock"), !spoken.contains(grow.title) else {
      fatalError("unexpected page accessibility labels: \(spoken)")
    }
    precondition(window.makeFirstResponder(host.views[node("before")]))
    window.sendEvent(key("\t", [], 48))
    let after = host.views[node("after")] as! NSTextField
    guard let editor = after.currentEditor(), window.firstResponder === editor else {
      fatalError("Tab stopped at \(String(describing: window.firstResponder))")
    }
    choose(grow)
    shows("size", "24", "choosing a command without a button")
    precondition(type("+", [.command, .shift], 24) && type("+", [.command, .shift], 24))
    shows("size", "36", "⌘+")
    view.update()
    guard !grow.isEnabled, !handler.validateMenuItem(grow) else {
      fatalError("a disabled command is available")
    }
    _ = type("+", [.command, .shift], 24)
    choose(grow)
    shows("size", "36", "a disabled command without a button")
    edit.update()
    guard !clean.isEnabled, link.isEnabled, folds(link, clean) else {
      fatalError("disabling the alternate also disabled the base")
    }
    _ = type("C", [.command, .shift, .option], 8)
    precondition(type("C", [.command, .shift], 8))
    called("-LCCCQQL", "the base beside a disabled alternate")
    let hidden = view.item(withTitle: "Hidden")!
    guard !hidden.isEnabled, !handler.validateMenuItem(hidden) else {
      fatalError("the command of a hidden button is available")
    }
    // A group without any box still offers its commands, and a hidden group does not.
    let alone = view.item(withTitle: "Alone")!
    let folded = view.item(withTitle: "Folded")!
    let chord = MacKeyChord.parse("Meta+Shift+K")!
    func checkGroup(_ visible: Bool, _ calls: String) {
      let claimed = handler.shortcutIndex[chord] != nil
      guard alone.isEnabled, handler.validateMenuItem(alone),
        folded.isEnabled == visible, handler.validateMenuItem(folded) == visible,
        claimed == visible
      else {
        fatalError(
          "group visible \(visible), item enabled \(folded.isEnabled), key claimed \(claimed)")
      }
      _ = type("K", [.command, .shift], 40)
      called(calls, "⇧⌘K with group visible \(visible)")
    }
    checkGroup(true, "-LCCCQQLF")
    precondition(host.performAccessiblePress(node("fold")))
    checkGroup(false, "-LCCCQQLF")
    precondition(host.performAccessiblePress(node("fold")))
    checkGroup(true, "-LCCCQQLFF")
  }
}
