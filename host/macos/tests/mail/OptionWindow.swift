extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError("\(label): \(text("label")), heard\(text("heard"))") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func check(_ ok: Bool, _ label: String) {
      if !ok { fatalError("\(label): \(text("label")), heard\(text("heard"))") }
    }
    // The device bit of each side, which AppKit sets beside the shared flag.
    let left = NSEvent.ModifierFlags(rawValue: NSEvent.ModifierFlags.option.rawValue | 0x20)
    let right = NSEvent.ModifierFlags(rawValue: NSEvent.ModifierFlags.option.rawValue | 0x40)
    let rightShift = NSEvent.ModifierFlags(rawValue: NSEvent.ModifierFlags.shift.rawValue | 0x4)
    func modifier(_ code: UInt16, _ down: NSEvent.ModifierFlags, in window: NSWindow) {
      NSApp.sendEvent(
        NSEvent.keyEvent(
          with: .flagsChanged, location: .zero, modifierFlags: down,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, characters: "", charactersIgnoringModifiers: "", isARepeat: false,
          keyCode: code)!)
    }
    func click(_ name: String, _ down: NSEvent.ModifierFlags) {
      let view = host.views[find(name)!]!
      let event = NSEvent.mouseEvent(
        with: .leftMouseUp, location: view.convert(NSPoint(x: 5, y: 5), to: nil),
        modifierFlags: down, timestamp: ProcessInfo.processInfo.systemUptime,
        windowNumber: view.window!.windowNumber, context: nil, eventNumber: 1, clickCount: 1,
        pressure: 0)!
      guard host.performAccessiblePress(find(name)!, mouse: event) else {
        fatalError("\(name) refused")
      }
    }
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs
    if !window.isKeyWindow { window.becomeKey() }
    until("mount") { find("send") != nil }

    // The key went down in another app, so only the press that opens the picker tells of it.
    check(window.makeFirstResponder(host), "the focus on the page")
    click("send", left)
    until("the picker") { find("label").flatMap { host.views[$0]?.window?.sheetParent } === window }
    let sheet = host.views[find("label")!]!.window!
    check(text("label") == "Copy to deck" && text("heard").isEmpty, "the opening press")
    modifier(58, [], in: sheet)
    until("the first release") { text("label") == "Move to deck" && text("heard") == " -Alt" }

    modifier(58, left, in: sheet)
    until("a press under a still pointer") { text("label") == "Copy to deck" }
    // The other Option key is still down after this release.
    modifier(61, left.union(right), in: sheet)
    modifier(58, right, in: sheet)
    until("one of two releases") { text("heard") == " -Alt Alt Alt -Alt" }
    check(text("label") == "Copy to deck", "the other Option key")
    modifier(61, [], in: sheet)
    until("the second release") { text("label") == "Move to deck" }

    // The release goes to another app, whatever else was down when this one lost it.
    modifier(58, left, in: sheet)
    modifier(60, left.union(rightShift), in: sheet)
    modifier(57, left.union(rightShift).union(.capsLock), in: sheet)
    until("two keys and Caps Lock") { text("heard").hasSuffix(" Alt Shift CapsLock") }
    NotificationCenter.default.post(name: NSApplication.didResignActiveNotification, object: nil)
    until("an inactive app") {
      text("label") == "Move to deck"
        && text("heard").split(separator: " ").suffix(2).sorted() == ["-Alt", "-Shift"]
    }

    // Caps Lock stayed on.
    modifier(57, [], in: sheet)
    until("Caps Lock off") { text("heard").hasSuffix(" -CapsLock") }

    // A program can post the key without the bit of its side.
    modifier(58, .option, in: sheet)
    until("a made press") { text("label") == "Copy to deck" && text("heard").hasSuffix(" Alt") }
    modifier(58, [], in: sheet)
    until("a made release") { text("label") == "Move to deck" }

    // An open menu hides the release.
    modifier(58, left, in: sheet)
    until("a press before a menu") { text("label") == "Copy to deck" }
    NotificationCenter.default.post(name: NSMenu.didEndTrackingNotification, object: nil)
    until("the end of the menu") { text("label") == "Move to deck" }
    click("finish", [])
    until("the action") { text("done") == "moved" }

    // A field that is being edited does not hide the key.
    check(sheet.makeFirstResponder(macFocusTargetView(host.views[find("name")!]!)), "the field")
    modifier(58, left, in: sheet)
    until("a press while editing") { text("label") == "Copy to deck" }
    modifier(58, [], in: sheet)
    until("a release while editing") { text("label") == "Move to deck" }
  }
}
