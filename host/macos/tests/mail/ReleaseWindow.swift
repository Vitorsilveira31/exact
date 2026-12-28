extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func log() -> String { find("log").flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError("waiting for \(label): \(log())") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func stroke(_ key: String, _ code: UInt16, up: Bool = false, in window: NSWindow) -> NSEvent {
      NSEvent.keyEvent(
        with: up ? .keyUp : .keyDown, location: .zero, modifierFlags: [],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, characters: key, charactersIgnoringModifiers: key, isARepeat: false,
        keyCode: code)!
    }
    func send(_ key: String, _ code: UInt16, up: Bool = false, in window: NSWindow) {
      let event = stroke(key, code, up: up, in: window)
      // An app in the background has no key window. The event monitor hears a release all the same.
      if up { NSApp.sendEvent(event) } else { window.sendEvent(event) }
    }
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs
    if !window.isKeyWindow { window.becomeKey() }
    until("mount") { find("options") != nil }

    // The first listener on the page hears only releases, so the press passes it.
    precondition(window.makeFirstResponder(host))
    send("a", 0, in: window)
    send("a", 0, up: true, in: window)
    until("a release at the page") { log() == "+a-a" }

    // The sheet covers the page and is the key window when the key comes up.
    send("b", 11, in: window)
    until("the press before the sheet") { log() == "+a-a+b" }
    guard host.performAccessiblePress(find("options")!) else { fatalError("options refused") }
    until("sheet") { find("done").flatMap { host.views[$0]?.window?.sheetParent } === window }
    let sheet = host.views[find("done")!]!.window!
    send("b", 11, up: true, in: sheet)
    until("a release under the sheet") { log() == "+a-a+b-b" }
    guard host.performAccessiblePress(find("done")!) else { fatalError("done refused") }
    until("no sheet") { window.attachedSheet == nil }

    // The focus leaves the field while its key is down.
    precondition(window.makeFirstResponder(host.views[find("answer")!]!))
    send("c", 8, in: window)
    until("the field's press") { log() == "+a-a+b-b[c" }
    precondition(window.makeFirstResponder(host))
    send("c", 8, up: true, in: window)
    until("the field's release") { log() == "+a-a+b-b[cc]" }

    // A field that hears only the release leaves each press to AppKit.
    precondition(window.makeFirstResponder(host.views[find("search")!]!))
    let editor = window.firstResponder as! NSTextView
    for (key, code) in [("x", UInt16(7)), ("\u{1b}", 53)] {
      precondition(!routeAppEditorKey(host, window, stroke(key, code, in: window)), key)
    }
    send("\u{1b}", 53, up: true, in: window)
    send("x", 7, in: window)
    precondition(editor.string == "x", "the field took no text")
    send("x", 7, up: true, in: window)
    until("the release at a field without keydown") { log().hasSuffix("[cc]Escape]x]") }
    precondition(window.makeFirstResponder(host))

    send("d", 2, in: window)
    until("a held key") { log().hasSuffix("+d") }
    NotificationCenter.default.post(name: NSApplication.didResignActiveNotification, object: nil)
    until("a release for an inactive app") { log().hasSuffix("+d-d") }
    send("d", 2, up: true, in: window)
    send("e", 14, in: window)
    until("one release") { log().hasSuffix("+d-d+e") }
  }
}
