extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let primary = sessionView, macCoreOffMain,
      let windows = windowRegistryStorage as? MacWindowRegistry
    else { fatalError("missing worker or registry") }
    func fail(_ reason: String) -> Never {
      FileHandle.standardError.write(Data(reason.utf8))
      exit(1)
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(20)
      while !ready() {
        if Date() >= deadline { fail(label) }
        window.layoutIfNeeded()
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func press(_ name: String, _ host: SessionView) {
      until(name) {
        host.window?.layoutIfNeeded()
        return host.testIds.first { $0.value == name }.map { host.performAccessiblePress($0.key) }
          ?? false
      }
    }
    press("another", primary)
    until("second window") {
      windows.findWindow(sessionId: 2, targetId: nil)?.sessionView?.snapshot != nil
    }
    let other = windows.findWindow(sessionId: 2, targetId: nil)!
    let old = other.sessionView!
    func word(_ kind: UInt32, _ value: UInt32) -> AppWindowUpdates.Update {
      (kind, value, 0, 0, 0, 0, 0, nil)
    }
    let route = "/login".unicodeScalars.map { word(115, $0.value) }
    let updates = [word(9, 0), word(114, UInt32(route.count))] + route + [word(9, 0)]
    guard restartWorkerWindow(old, updates) else { fail("worker refused restart") }
    // Hold the retiring worker until its successor has delivered a scene.
    let held = retiringSessions.removeValue(forKey: ObjectIdentifier(old))!
    until("replacement") { other.sessionView !== old && other.sessionView?.snapshot != nil }
    let next = other.sessionView!
    held.teardownForTermination()
    if next.sessionId == old.sessionId {
      fail("replacement reused retiring worker id \(old.sessionId)")
    }
    precondition(windows.findWindow(sessionId: old.sessionId, targetId: nil) == nil)
    precondition(windows.findWindow(sessionId: next.sessionId, targetId: nil) === other)
    precondition(next.startURL == "/login" && windows.liveCount == 2)
    press("ask", primary)
    until("confirmation sheet") { window.attachedSheet != nil }
    press("logout", primary)
    until("primary restart") {
      window.sessionView !== primary && window.sessionView?.snapshot != nil
    }
    precondition(window.sessionView?.startURL == "/login" && windows.liveCount == 2)
    until("old account sheet remained open") { window.attachedSheet == nil }
    print("Checked worker restart in two windows")
  }
}
