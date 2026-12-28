import AppKit

/// Sends keys to a window as if it had the focus.
@MainActor final class DialogKeys {
  let host: SessionView
  private var faults: [String] = []

  init(_ host: SessionView) { self.host = host }

  /// Gives a sheet, a popover and an alert windows of their own. `--exact-background` draws them
  /// as cards in the page.
  func useWindows() {
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs
  }
  var dialogs: MacDialogHost { host.dialogHostStorage as! MacDialogHost }

  func node(_ name: String) -> UInt32 {
    wait("the view \(name)") { host.testIds.contains { $0.value == name } }
    return host.testIds.first { $0.value == name }!.key
  }
  func window(of name: String) -> NSWindow? { host.views[node(name)]?.window }

  func wait(_ what: String, until done: () -> Bool) {
    if !turns(until: done) { fatalError("no \(what)") }
  }
  /// Runs the main loop until the condition holds. Returns false if it does not within the limit.
  @discardableResult
  private func turns(_ limit: TimeInterval = 20, until done: () -> Bool = { false }) -> Bool {
    let end = Date(timeIntervalSinceNow: limit)
    while !done() {
      if Date() > end { return false }
      RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.01))
    }
    return true
  }

  func press(_ button: String) { precondition(host.performAccessiblePress(node(button))) }
  /// The press of a button can close its popover.
  func open(_ dialog: String) {
    let id = node(dialog)
    if dialogs.stack.last?.node == id { return }
    press("open-" + dialog)
    wait("open \(dialog)") {
      guard dialogs.stack.last?.node == id, let front = macInputWindow(host) else { return false }
      return front === host.window || front.sheetParent != nil || front.parent != nil
    }
  }
  func close(_ dialog: String) {
    dialogs.dismissDialog(node(dialog), notifyClose: true)
    expectClosed(dialog, "Closing it")
  }
  func expectClosed(_ dialog: String, _ why: String) {
    let id = node(dialog)
    if !turns(until: { !dialogs.isOpenDialog(id) }) { fault("\(why) left \(dialog) open") }
  }

  private static let codes: [String: UInt16] = [
    "a": 0, "i": 34, "j": 38, "k": 40, "o": 31, "u": 32, "\u{1b}": 53, "\u{f702}": 123,
  ]

  func send(_ key: String, _ flags: NSEvent.ModifierFlags, to window: NSWindow? = nil) {
    let window = window ?? macInputWindow(host)!
    let made = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: flags,
      timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
      context: nil, characters: key, charactersIgnoringModifiers: key, isARepeat: false,
      keyCode: Self.codes[key]!)!
    // As `NSApplication.sendEvent` does for its key window: the app's event monitor, the key
    // equivalents of the window and of the menu bar, and then the window.
    guard let event = host.monitorInput(made) else { return }
    if flags.isDisjoint(with: [.command, .control])
      || !window.performKeyEquivalent(with: event)
        && NSApp.mainMenu?.performKeyEquivalent(with: event) != true
    {
      window.sendEvent(event)
    }
  }

  /// What the key adds to the log, alone and with Command.
  func expect(
    _ what: String, _ letters: String, key: String = "k", plain: String? = nil,
    in window: NSWindow? = nil, again: () -> Void = {}
  ) {
    expect(what, plain ?? letters, key, [], in: window)
    again()
    expect(what, letters, key, .command, in: window)
  }
  func expect(
    _ what: String, _ wanted: String, _ key: String, _ flags: NSEvent.ModifierFlags,
    in window: NSWindow? = nil
  ) {
    let before = log
    send(key, flags, to: window)
    if !wanted.isEmpty { turns(5) { log != before } }
    // A key that nothing hears, or that two buttons hear, shows only by waiting.
    turns(0.1)
    let heard = String(log.dropFirst(before.count))
    if heard != wanted {
      let name = (flags.isEmpty ? "" : flags == .command ? "Command-" : "Option-") + key
      fault("\(what): \(name) gave '\(heard)', not '\(wanted)'")
    }
  }
  private var log: String { host.snapshot?.text(node("log")) ?? "" }

  private func fault(_ what: String) { faults.append(what) }
  func check(_ holds: Bool, _ what: String) { if !holds { fault(what) } }
  func finish() { if !faults.isEmpty { fatalError(faults.joined(separator: "\n")) } }
}
