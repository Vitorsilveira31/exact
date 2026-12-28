extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    func fail(_ message: String) -> Never {
      FileHandle.standardError.write(Data((message + "\n").utf8))
      fatalError(message)
    }
    func check(_ ok: Bool, _ message: String = "", line: Int = #line) {
      if !ok { fail("line \(line) \(message)") }
    }
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fail("missing window or wrong owner")
    }
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs
    func find(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    func press(_ name: String) { check(host.performAccessiblePress(find(name))) }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(5)
      while !ready() {
        if Date() > deadline { fail("waiting for \(label)") }
        RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    until("presentation controls") { host.testIds.values.contains("accept") }
    let id = find("accept")
    let panel = find("review")
    for (button, count) in [("modal", 1), ("invoke", 2)] {
      check(host.snapshot!.inert(id), "Accept is active before \(button)")
      press(button)
      until("sheet") { host.views[id]?.window?.sheetParent === window }
      check(dialogs.modal == panel && !host.snapshot!.inert(id))
      check(host.focusMacNodeById(id, notifyEngine: true))
      check(host.activeFocusedMacNodeId() == id)
      check(host.snapshot!.inert(find("blocked")))
      press("accept")
      until("dismissal") {
        dialogs.modal == nil && window.attachedSheet == nil
          && host.snapshot?.text(find("count")) == "Accepted \(count)"
      }
    }
    press("popover")
    until("popover command") { macEditsSettled(host) }
    check(dialogs.modal == nil && host.snapshot!.inert(id))
    check(!host.focusMacNodeById(id, notifyEngine: true))
  }
}
