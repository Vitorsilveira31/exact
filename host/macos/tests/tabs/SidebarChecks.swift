/// Waits for the engine, which answers from its worker. A release build stops without a word, so
/// the report names the check.
@MainActor private func expect(
  _ holds: @autoclosure () -> Bool, _ what: @autoclosure () -> String, line: Int = #line
) {
  let end = Date().addingTimeInterval(5)
  while Date() < end {
    if holds() { return }
    _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
  }
  try! "line \(line) \(what())".write(toFile: "report.json", atomically: true, encoding: .utf8)
  preconditionFailure()
}

@MainActor private struct SidebarChecks {
  let window: NSWindow
  let host: SessionView
  let sidebar: MacTabSidebar

  /// AppKit moves the sidebar in an animation, which stands still while the screen is locked.
  init(window: NSWindow, host: SessionView, sidebar: MacTabSidebar) {
    (self.window, self.host, self.sidebar) = (window, host, sidebar)
    sidebar.splitViewItems[0].animations = ["collapsed": NSNull()]
  }

  var list: NSOutlineView { sidebar.list }
  var edge: CGFloat { host.convert(host.bounds, to: nil).minX }

  func id(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
  func view(_ name: String) -> NSView? { id(name).flatMap { host.views[$0] } }
  func width(_ name: String) -> CGFloat {
    CGFloat(id(name).flatMap { host.snapshot?.node($0)?.width } ?? -1)
  }

  func shows(_ page: String) -> Bool {
    view("page-\(page)").map { !$0.isHiddenOrHasHiddenAncestor } ?? false
  }

  private var pages: [String] {
    host.testIds.values.filter { $0.hasPrefix("page-") && shows(String($0.dropFirst(5))) }
  }

  func press(_ name: String) {
    _ = host.performAccessiblePress(id(name)!)
  }

  /// The chosen tab, the page that shows and the width that the engine gave it.
  func shows(_ row: Int, _ page: String, _ width: CGFloat, _ what: String, line: Int = #line) {
    expect(
      list.selectedRow == row && shows(page) && self.width("content") == width,
      "\(what): row \(list.selectedRow), \(pages), \(self.width("content")) of \(width)",
      line: line)
  }

  func send(_ event: NSEvent) {
    NSApp.postEvent(event, atStart: true)
    let mask = NSEvent.EventTypeMask(type: event.type)
    guard
      let next = NSApp.nextEvent(
        matching: mask, until: .distantPast, inMode: .default, dequeue: true)
    else { return }
    window.sendEvent(next)
  }

  func key(
    _ code: UInt16, _ character: Int, _ modifiers: NSEvent.ModifierFlags = [.numericPad, .function]
  ) {
    let text = String(UnicodeScalar(character)!)
    for type in [NSEvent.EventType.keyDown, .keyUp] {
      send(
        NSEvent.keyEvent(
          with: type, location: .zero, modifierFlags: modifiers,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, characters: text, charactersIgnoringModifiers: text, isARepeat: false,
          keyCode: code)!)
    }
  }
  func down() { key(125, NSDownArrowFunctionKey) }
  func up() { key(126, NSUpArrowFunctionKey) }
  func tab() { key(48, NSTabCharacter, []) }
  func backTab() { key(48, NSBackTabCharacter, .shift) }

  /// Whether the Tab key is in the list, or else in the page.
  func focused(_ inList: Bool, _ what: String, line: Int = #line) {
    expect(
      inList
        ? window.firstResponder === list
        : (window.firstResponder as? NSView)?.isDescendant(of: host) == true,
      "\(what): \(String(describing: window.firstResponder))", line: line)
  }

  /// The views that the Tab key visits.
  func stops() -> [NSView] {
    host.rebuildKeyViewLoopIfNeeded()
    var found: [NSView] = []
    var stop: NSView? = host
    while let next = stop?.nextKeyView, !found.contains(where: { $0 === next }) {
      found.append(next)
      stop = next
    }
    return found
  }

  var items: [NSToolbarItem.Identifier] { window.toolbar?.items.map(\.itemIdentifier) ?? [] }

  /// The buttons of the toolbar from left to right, with their left edges in the window.
  func buttons() -> [(x: CGFloat, view: NSAccessibilityProtocol)] {
    func all(_ part: Any) -> [NSAccessibilityProtocol] {
      guard let part = part as? NSAccessibilityProtocol else { return [] }
      return part.accessibilityRole() == .button
        ? [part] : (part.accessibilityChildren() ?? []).flatMap(all)
    }
    let bar = window.accessibilityChildren()?.first {
      ($0 as? NSAccessibilityProtocol)?.accessibilityRole() == .toolbar
    }
    return (bar.map(all) ?? []).map { ($0.accessibilityFrame().minX - window.frame.minX, $0) }
      .sorted { $0.x < $1.x }
  }

  /// Presses the button of the sidebar.
  func toggle(line: Int = #line) {
    let hidden = list.isHiddenOrHasHiddenAncestor
    let pressed = buttons().first?.view.accessibilityPerformPress()
    expect(
      list.isHiddenOrHasHiddenAncestor != hidden,
      "the button left the sidebar as it was, pressed: \(String(describing: pressed))", line: line)
  }

  func click(_ row: Int) {
    let box = list.convert(list.rect(ofRow: row), to: nil)
    func mouse(_ type: NSEvent.EventType) -> NSEvent {
      NSEvent.mouseEvent(
        with: type, location: NSPoint(x: box.midX, y: box.midY), modifierFlags: [],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseDown ? 1 : 0)!
    }
    for type in [NSEvent.EventType.leftMouseDown, .leftMouseUp] {
      NSApp.postEvent(mouse(type), atStart: false)
    }
    while let next = NSApp.nextEvent(
      matching: [.leftMouseDown, .leftMouseUp], until: Date().addingTimeInterval(0.1),
      inMode: .default, dequeue: true)
    {
      NSApp.sendEvent(next)
    }
  }
}
