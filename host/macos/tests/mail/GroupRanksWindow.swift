extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func view(_ name: String) -> NSView? {
      host.testIds.first { $0.value == name }.flatMap { host.views[$0.key] }
    }
    let limit = Date().addingTimeInterval(5)
    while view("after") == nil, Date() < limit {
      _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
    }
    // No event loop has run. If a key is the first to ask for events, AppKit can lock up.
    _ = NSApp.nextEvent(matching: .any, until: nil, inMode: .default, dequeue: false)
    window.layoutIfNeeded()
    window.becomeKey()
    var failures: [String] = []
    func key(_ characters: String, _ code: UInt16, _ target: String) {
      window.sendEvent(
        NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, characters: characters, charactersIgnoringModifiers: characters,
          isARepeat: false, keyCode: code)!)
      let focused = host.activeFocusedMacNodeId().flatMap { host.testIds[$0] } ?? "nothing"
      if focused != target { failures.append("key \(code) focuses \(focused), not \(target)") }
    }
    if !window.makeFirstResponder(view("before")) { failures.append("before refuses the focus") }
    // Only the system's own setting makes the plain group a stop.
    if NSApp.isFullKeyboardAccessEnabled { key("\t", 48, "one") }
    key("\t", 48, "two")
    key(String(NSEvent.SpecialKey.rightArrow.unicodeScalar), 124, "three")
    key("\t", 48, "check")
    key("\t", 48, "toggle")
    key("\t", 48, "after")
    if !failures.isEmpty { fatalError(failures.joined(separator: "\n")) }
  }
}
