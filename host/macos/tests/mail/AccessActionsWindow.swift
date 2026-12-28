extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func actions(_ name: String) -> [NSAccessibilityCustomAction] {
      guard let view = find(name).flatMap({ host.views[$0] }),
        let element = NSAccessibility.unignoredDescendant(of: view) as? NSAccessibilityProtocol
      else { return [] }
      return element.accessibilityCustomActions() ?? []
    }
    func names(_ name: String) -> [String] { actions(name).map(\.name) }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline {
          fatalError("waiting for \(label): \(names("sentence")), \(names("speed"))")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func state() -> String? { find("state").flatMap { host.snapshot?.text($0) } }
    func press(_ name: String) {
      precondition(host.performAccessiblePress(find(name)!), "press \(name)")
    }

    until("the sentence") { state() == "Paused" }
    precondition(names("sentence") == ["Listen"], "\(names("sentence"))")
    precondition(names("speed") == ["Listen", "Lock"], "\(names("speed"))")
    let listen = actions("sentence")[0]
    let focus = window.firstResponder
    precondition(listen.handler?() == true, "Listen refused")
    until("the handler to run") { state() == "Playing" }
    precondition(window.firstResponder === focus, "Listen moved the focus")
    precondition(actions("sentence")[0] === listen, "a press replaced the action")

    press("lock")
    until("the button to be disabled") { names("speed") == ["Unlock"] }
    precondition(names("sentence").isEmpty, "a disabled button kept its action")
    precondition(listen.handler?() == false && state() == "Playing", "a disabled button pressed")
    precondition(actions("speed")[0].handler?() == true, "Unlock refused")
    until("the button to be enabled") { names("sentence") == ["Listen"] }

    press("swap")
    until("the new button") { names("sentence") == ["Listen again"] }
    precondition(listen.handler?() == false && state() == "Playing", "a retired button pressed")
    precondition(actions("sentence")[0].handler?() == true, "Listen again refused")
    until("the new handler to run") { state() == "Paused" }
    window.orderOut(nil)
  }
}
