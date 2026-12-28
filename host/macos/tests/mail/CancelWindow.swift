extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    func until(_ label: String, _ condition: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !condition() {
        if Date() >= deadline { fatalError("waiting for \(label)") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func id(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView? { id(name).flatMap { host.views[$0] } }
    func press(_ name: String) { precondition(host.performAccessiblePress(id(name)!)) }
    let cancel = #selector(NSView.accessibilityPerformCancel)
    var failures = [String]()
    func check(_ ok: Bool, _ label: String) {
      if !ok { failures.append(label) }
    }
    func offers(_ name: String) -> Bool {
      view(name)?.isAccessibilitySelectorAllowed(cancel) == true
    }
    until("selection") { view("row")?.accessibilityLabel() == "Selected 0" }
    window.resignKey()
    check(!offers("row"), "inactive window")
    window.becomeKey()
    var count = 0
    func exercise(_ name: String, _ source: NSView?) {
      guard let source else { return failures.append("missing " + name) }
      check(source.isAccessibilitySelectorAllowed(cancel), name)
      let element = NSAccessibility.unignoredDescendant(of: source) as? NSAccessibilityProtocol
      if element?.isAccessibilitySelectorAllowed(cancel) == true,
        element?.accessibilityPerformCancel() == true
      {
        count += 1
        until("one press from \(name)") {
          view("row")?.accessibilityLabel() == "Selected \(count)"
        }
      } else {
        failures.append("exposed \(name) \(String(describing: element))")
      }
    }
    for name in [
      "row", "label", "scroll", "draft", "read", "date", "time", "both", "empty", "file",
    ] {
      exercise(name, view(name))
    }
    exercise("search", (window.toolbar?.items.last as? NSSearchToolbarItem)?.searchField)
    let workspace = host.workspaceStorage as! MacWorkspace
    workspace.toggleTable()
    exercise("table", workspace.keyView(id("scroll")!))
    workspace.toggleTable()
    let button = view("cancel")!
    button.alphaValue = 0
    check(!offers("row"), "transparent button")
    button.alphaValue = 1
    _ = host.routeSheets.prepare([])
    check(!offers("row"), "pending route")
    _ = host.routeSheets.settle(host)
    press("toggle")
    until("competition") { view("other")?.isAccessibilityEnabled() == true }
    check(!offers("row") && !host.accessibilityPerformCancel(), "two buttons")
    press("toggle")
    until("single target") { view("other")?.isAccessibilityEnabled() == false }
    press("show")
    until("dialog") { macModalDialog(host) != nil }
    check(!offers("row") && !host.accessibilityPerformCancel(), "dialog")
    press("done")
    until("dismissal") { macModalDialog(host) == nil }
    press("open")
    until("sheet") {
      view("leave")?.window?.sheetParent === window && !host.routeSheets.probePending
    }
    check(!offers("row") && !host.accessibilityPerformCancel(), "covered page")
    check(offers("choice"), "sheet text")
    if view("choice")?.accessibilityPerformCancel() != true {
      failures.append("sheet Cancel")
      press("leave")
    }
    until("home") { host.routeSheets.front == nil && !host.routeSheets.transitioning }
    window.becomeKey()
    press("move")
    until("toolbar") { window.toolbar?.items.contains { $0.label == "Exit" } == true }
    let item = window.toolbar!.items.first { $0.label == "Exit" }!
    window.toolbar!.isVisible = false
    check(!offers("label"), "hidden toolbar")
    window.toolbar!.isVisible = true
    item.isEnabled = false
    check(!offers("label"), "disabled toolbar item")
    item.isEnabled = true
    let focus = window.firstResponder
    check(offers("row") && offers("label"), "toolbar")
    if view("label")?.accessibilityPerformCancel() == true {
      until("one press") { view("row")?.accessibilityLabel() == "Selected \(count + 1)" }
    } else {
      failures.append("toolbar Cancel")
    }
    check(window.firstResponder === focus, "focus moved")
    check(!offers("row") && !host.accessibilityPerformCancel(), "mode ended")
    press("toggle")
    until("available again") { view("other")?.isAccessibilityEnabled() == true }
    check(offers("label"), "latest action")
    host.retireWindow()
    check(!offers("label"), "retired window")
    if !failures.isEmpty { fatalError("\(failures)") }
  }
}
