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
    func turn() { _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05)) }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline {
          let seen = ["word", "message", "grip-a", "grip-b"].map { "\($0) \(names($0))" }
          fatalError("waiting for \(label): \(seen)")
        }
        turn()
      }
    }
    func press(_ name: String) {
      precondition(host.performAccessiblePress(find(name)!), "press \(name)")
    }
    func played(_ count: Int) -> Bool {
      find("state").flatMap { host.snapshot?.text($0) } == "Played \(count)"
    }

    // The closed dialog keeps Define in the scene.
    until("the word") { names("word") == ["Listen"] }

    // A swipe row and a reorder handle offer their own actions after the named ones.
    until("the swipe row") { names("message") == ["Listen", "Pin"] }
    until("the handles") {
      names("grip-a") == ["Listen", "Move down"] && names("grip-b") == ["Listen", "Move up"]
    }
    precondition(actions("message")[1].handler?() == true, "Pin refused")
    until("the row to update") { names("message") == ["Listen", "Unpin"] }
    precondition(actions("grip-a")[0].handler?() == true, "Listen refused on the handle")
    until("the press") { played(1) }
    precondition(names("message") == ["Listen", "Unpin"], "\(names("message"))")
    precondition(names("grip-a") == ["Listen", "Move down"], "\(names("grip-a"))")
    precondition(actions("grip-a")[1].handler?() == true, "Move down refused")
    until("the move") { names("grip-a") == ["Listen", "Move up"] }
    precondition(names("grip-b") == ["Listen", "Move down"], "\(names("grip-b"))")

    // A button that is not displayed takes its action from every element.
    let listen = actions("word")[0]
    press("tuck")
    until("Listen to go") { names("word").isEmpty }
    precondition(names("message") == ["Unpin"], "\(names("message"))")
    precondition(names("grip-a") == ["Move up"], "\(names("grip-a"))")
    precondition(listen.handler?() == false && played(1), "a button that is not displayed pressed")
    press("tuck")
    until("Listen to return") { names("word") == ["Listen"] }

    // An open modal dialog offers its own buttons and covers the others.
    press("more")
    until("the dialog") { names("word") == ["Define"] }
    let define = actions("word")[0]
    press("close")
    until("the dialog to close") { names("word") == ["Listen"] }
    precondition(define.handler?() == false && played(1), "a closed dialog's button pressed")

    // An empty label is no name, so its box needs no view.
    let named = find("named")!
    precondition(host.views[named] == nil, "a box without a name got a view")
    press("name")
    until("the name") { host.views[named]?.accessibilityLabel() == "Filters" }
    press("name")
    until("the name to go") { host.views[named] == nil }

    let covered = actions("word")[0]
    press("open")
    until("the next page") { find("back") != nil && names("word").isEmpty }
    precondition(covered.handler?() == false, "a covered page's button pressed")
    press("back")
    until("the first page") { names("word") == ["Listen"] }
    window.orderOut(nil)
  }
}
