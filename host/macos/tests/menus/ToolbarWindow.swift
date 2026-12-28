extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("wrong session") }
    func shows(_ page: String) -> Bool {
      host.testIds.first(where: { $0.value == "at" }).flatMap { host.snapshot?.text($0.key) }
        == page
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > limit { fatalError("waiting for \(label)") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func button() -> NSButton? {
      window.toolbar?.items.lazy.compactMap { $0.view as? NSButton }.first {
        $0.title == "Previous"
      }
    }
    func click(_ type: NSEvent.EventType, _ modifiers: NSEvent.ModifierFlags) {
      let button = button()!
      let event = NSEvent.mouseEvent(
        with: type, location: button.convert(NSPoint(x: 4, y: 4), to: nil),
        modifierFlags: modifiers, timestamp: 0, windowNumber: window.windowNumber, context: nil,
        eventNumber: 0, clickCount: 1, pressure: 1)!
      if type == .rightMouseDown {
        button.rightMouseDown(with: event)
      } else {
        button.mouseDown(with: event)
      }
    }
    until("mount") { shows("C") && button() != nil }
    window.becomeKey()
    let menus = host.menuHostStorage as! MacMenuHost
    button()!.performClick(nil)
    until("a click") { shows("B") }
    precondition(menus.activeContextMenu == nil)
    for (type, modifiers) in [
      (NSEvent.EventType.rightMouseDown, NSEvent.ModifierFlags()), (.leftMouseDown, .control),
    ] {
      click(type, modifiers)
      until("the menu") { menus.activeContextMenu != nil }
      precondition(menus.activeContextMenu!.items.map(\.title) == ["B", "A"])
      precondition(shows("B"), "opening the menu ran the button's action")
      menus.menuDidClose(menus.activeContextMenu!)
    }
    click(.rightMouseDown, [])
    until("the menu again") { menus.activeContextMenu != nil }
    menus.activeContextMenu!.performActionForItem(at: 1)
    until("the choice") { shows("A") }
    // The first page has no history, so its button has no menu.
    until("a button without a menu") { button() == nil }
  }
}
