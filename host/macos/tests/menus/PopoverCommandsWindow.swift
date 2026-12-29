private final class WatchedMenu: NSMenu {
  var reads = 0
  override var items: [NSMenuItem] {
    get {
      reads += 1
      return super.items
    }
    set { super.items = newValue }
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing popover window or wrong engine")
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        guard Date() < deadline else { fatalError("waiting for \(label) \(host.sessionError())") }
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    until("first frame") { host.firstFrameTime != nil }
    guard let scene = host.snapshot, let dialogs = host.dialogHostStorage as? MacDialogHost,
      let bar = NSApp.mainMenu
    else { fatalError("missing presentation") }
    func find(_ name: String) -> UInt32 {
      guard let id = host.testIds.first(where: { $0.value == name })?.key else { fatalError(name) }
      return id
    }
    let popover = find("options")
    let anchor = find("anchor")
    let counts = find("counts")
    func press(_ name: String) {
      guard host.performAccessiblePress(find(name)) else { fatalError(name) }
    }
    func check(_ value: String, open: Bool) {
      until(value) { scene.text(counts) == value }
      guard dialogs.openDialogIds == (open ? [popover] : []), host.views[popover]?.isHidden == !open
      else { fatalError("visibility at \(value)") }
    }
    func menu() -> NSMenuItem? {
      bar.items.first { $0.submenu?.title == "Actions" }?.submenu?.items.first
    }
    precondition(menu() == nil)
    let watched = bar.items.prefix(2).map { item in
      let menu = WatchedMenu(title: item.submenu!.title)
      item.submenu = menu
      return menu
    }
    // AppKit reads a submenu while attaching it.
    for menu in watched { menu.reads = 0 }
    window.becomeKey()
    guard watched.allSatisfy({ $0.reads == 0 }) else {
      fatalError("read standard items for a command without a shortcut")
    }
    guard let item = menu(), let action = item.action, let target = item.target else {
      fatalError("missing command in key window")
    }
    window.resignKey()
    precondition(menu() == nil)
    _ = NSApp.sendAction(action, to: target, from: item)
    window.becomeKey()
    let generation = scene.node(popover)!.generation
    func expectRefusal(_ source: UInt32, staleTarget: UInt32 = 0, staleSource: UInt32 = 0) {
      dialogs.applyDialogCommands([
        MacDialogCommand(
          target: popover, action: 4, generation: generation + staleTarget,
          source: source, sourceGeneration: scene.node(source)!.generation + staleSource)
      ])
      precondition(dialogs.openDialogIds.isEmpty && dialogs.presentedCount == 0)
    }
    expectRefusal(anchor, staleTarget: 1)
    expectRefusal(anchor, staleSource: 1)
    expectRefusal(find("inert"))
    expectRefusal(find("sheet"))
    let view = host.views[anchor]!
    let parentView = view.superview!
    let size = view.frame.size
    view.setFrameSize(.zero)
    expectRefusal(anchor)
    view.setFrameSize(size)
    view.removeFromSuperview()
    expectRefusal(anchor)
    parentView.addSubview(view)
    guard let current = menu(), let command = current.action,
      NSApp.sendAction(command, to: current.target, from: current)
    else { fatalError("key window menu command") }
    check("1/0/0", open: true)
    let anchored = host.views[popover]!.superview!.frame
    let button = host.views[find("plain")]!
    let rect = button.convert(button.bounds, to: host)
    precondition(anchored.minY == floor(rect.maxY + 6))
    press("cycle")
    check("1/0/1", open: true)
    precondition(dialogs.presentedCount == 2)
    press("hide")
    check("1/1/1", open: false)
    press("plain")
    check("2/1/1", open: true)
    precondition(dialogs.presentedCount == 3)
    precondition(host.views[popover]!.superview!.frame != anchored)
    let escape = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
      windowNumber: window.windowNumber, context: nil, characters: "\u{1B}",
      charactersIgnoringModifiers: "\u{1B}", isARepeat: false, keyCode: 53)!
    precondition(host.dispatchMacKeyEvent(escape))
    check("2/2/1", open: false)
    let box = find("layoutBox")
    let placement = host.placement(box, in: scene)
    precondition(host.views[box] == nil && !placement.frame.isEmpty)
    press("layout")
    check("3/2/1", open: true)
    let overlay = host.views[popover]!.superview!.frame
    let boxRect = placement.parent.convert(placement.frame, to: host)
    precondition(overlay.minY == floor(boxRect.maxY + 6))
    let panel = host.views[popover]!.superview!
    press("mirror")
    until("row moves") {
      host.placement(box, in: scene).frame.minX == placement.frame.minX + 280
    }
    let moved = host.placement(box, in: scene)
    let movedRect = moved.parent.convert(moved.frame, to: host)
    precondition(
      host.views[popover]?.superview === panel && panel.frame.minX == floor(movedRect.minX))
    check("3/2/1", open: true)
    press("hide")
    check("3/3/1", open: false)

    let sheet = find("sheet")
    press("nested")
    until("popover over sheet") { scene.text(counts) == "4/3/1" }
    precondition(dialogs.openDialogIds == [sheet, popover])
    dialogs.dismissDialog(sheet, notifyClose: true)
    check("4/4/1", open: false)
    precondition(scene.node(popover)?.generation == generation)

    if !macCoreOffMain {
      press("search")
      until("focus hides search") { scene.text(find("focusPair")) == "closed,closed" }
      precondition(dialogs.openDialogIds.isEmpty)
    }
    let menus = host.menuHostStorage as! MacMenuHost
    func shortcut(_ key: String) -> Bool {
      menus.dispatchShortcut(MacKeyChord.parse(key)!)
    }
    guard !shortcut("D") else { fatalError("closed popover took a letter") }
    for (index, key) in ["Control+D", "Meta+D", "ArrowDown"].enumerated() {
      precondition(shortcut(key), key)
      until(key) { scene.text(find("letters")) == String(index + 1) }
    }
    press("anchor")
    check("5/4/1", open: true)
    precondition(shortcut("D"))
    until("popover letter") { scene.text(find("letters")) == "4" }
    dialogs.popoverClosedByPlatform(popover)
    dialogs.popoverClosedByPlatform(popover)
    check("5/5/1", open: false)
    precondition(!shortcut("D"))
    press("reopen")
    check("6/5/1", open: true)
    press("remove")
    until("removed") { scene.node(popover) == nil }
    dialogs.popoverClosedByPlatform(popover)
    precondition(dialogs.openDialogIds.isEmpty && scene.text(counts) == "6/5/1")
    for (row, letters) in [("delete", "4"), ("rename", "5")] {
      press("item")
      until("item menu") { dialogs.openDialogIds == [find("itemMenu")] }
      press(row)
      until("dialog from \(row)") { dialogs.openDialogIds == [sheet] }
      until("action of \(row)") { scene.text(find("letters")) == letters }
      dialogs.dismissDialog(sheet, notifyClose: true)
      until("closed dialog") { dialogs.openDialogIds.isEmpty }
    }
    let sentence = find("sentence")
    let reading = find("reading")
    let scroll = host.views[sentence] as! NSScrollView
    let area = scroll.documentView as! NSTextView
    let surface = host
    let word = NSRange(location: 5, length: 2)
    func expected() -> CGRect {
      let line = area.firstRect(forCharacterRange: word, actualRange: nil)
      let local = area.convert(window.convertFromScreen(line), from: nil)
      return area.convert(local.intersection(area.visibleRect), to: surface)
    }
    func readingPanel() -> NSView? { dialogs.openBackgroundOverlays[reading] }
    func checkRange(_ label: String) {
      until(label) {
        guard let rect = readingPanel()?.frame else { return false }
        let box = expected()
        return !box.isEmpty && rect.minX == floor(max(8, box.minX))
          && rect.minY == floor(max(8, box.maxY + 6))
      }
    }
    dialogs.applyDialogCommands([
      MacDialogCommand(
        target: reading, action: 4, generation: scene.node(reading)!.generation,
        source: sentence, sourceGeneration: scene.node(sentence)!.generation &+ 1,
        sourceRect: CGRect(x: 5, y: 7, width: -CGFloat.infinity, height: 0))
    ])
    precondition(readingPanel() == nil)
    press("readWord")
    checkRange("second occurrence")
    let initial = expected()
    scroll.setFrameSize(NSSize(width: 80, height: 66))
    scroll.layoutSubtreeIfNeeded()
    followAppNamedBoxes(host, host.snapshot!)
    checkRange("reflow")
    precondition(expected() != initial)
    let line = area.convert(expected(), from: surface)
    scroll.contentView.scroll(to: NSPoint(x: 0, y: ceil(line.midY)))
    checkRange("partial clipping")
    scroll.contentView.scroll(to: NSPoint(x: 0, y: ceil(line.maxY + 5)))
    until("offscreen") { readingPanel() == nil }
    scroll.contentView.scroll(to: .zero)
    press("readWord")
    checkRange("reopen")
    host.views[sentence] = NSScrollView()
    followAppNamedBoxes(host, host.snapshot!)
    precondition(readingPanel() == nil)
    area.string = String(repeating: "abc def ghi\n", count: 300)
    area.scrollToEndOfDocument(nil)
    window.layoutIfNeeded()
    area.textLayoutManager!.textViewportLayoutController.layoutViewport()
    scroll.contentView.scroll(to: .zero)
    let range = CGRect(x: 5, y: 7, width: -CGFloat.infinity, height: 0)
    precondition(macPopoverFragment(scroll, range, surface) != nil)

    let field = NSTextField(string: "iiiiiAB")
    let other = NSTextField(string: "other")
    for (index, control) in [field, other].enumerated() {
      control.frame = CGRect(x: 20, y: 150 + 40 * index, width: 160, height: 32)
      host.addSubview(control)
    }
    host.views[sentence] = field
    precondition(window.makeFirstResponder(other))
    dialogs.applyDialogCommands([
      MacDialogCommand(
        target: reading, action: 4, generation: scene.node(reading)!.generation,
        source: sentence, sourceGeneration: scene.node(sentence)!.generation, sourceRect: range)
    ])
    let idle = readingPanel()!.frame.minX
    precondition(window.makeFirstResponder(field))
    let shared = field.currentEditor() as! NSTextView
    let all = NSRange(location: 0, length: 7)
    shared.insertText("WWWWWAB", replacementRange: all)
    precondition(readingPanel()!.frame.minX > idle)
    precondition(window.makeFirstResponder(other))
    precondition(other.currentEditor() === shared)
    shared.insertText("x", replacementRange: NSRange(location: 0, length: 5))
    precondition(readingPanel() != nil)
    precondition(window.makeFirstResponder(field))
    shared.insertText("x", replacementRange: all)
    precondition(readingPanel() == nil)
    precondition(window.makeFirstResponder(other))
    field.cell!.isScrollable = true
    field.stringValue = String(repeating: "W", count: 40)
    precondition(window.makeFirstResponder(field))
    shared.moveToEndOfDocument(nil)
    shared.scrollRangeToVisible(NSRange(location: 40, length: 0))
    window.layoutIfNeeded()
    let tail = CGRect(x: 38, y: 40, width: -CGFloat.infinity, height: 0)
    dialogs.applyDialogCommands([
      MacDialogCommand(
        target: reading, action: 4, generation: scene.node(reading)!.generation,
        source: sentence, sourceGeneration: scene.node(sentence)!.generation, sourceRect: tail)
    ])
    precondition(readingPanel() != nil)
    precondition(window.makeFirstResponder(other))
    until("idle field clips the tail") { readingPanel() == nil }
    host.views[sentence] = scroll
    window.resignKey()
    precondition(menu() == nil)
  }
}
