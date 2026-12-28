extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func rows() -> [NSMenuItem] {
      let search = window.toolbar?.items.compactMap { $0 as? NSSearchToolbarItem }.first
      return search?.searchField.searchMenuTemplate?.items ?? []
    }
    func live(_ item: NSMenuItem) -> Bool {
      (item.target as? NSMenuItemValidation)?.validateMenuItem(item) == true
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(4)
      while !ready() {
        guard Date() < deadline else {
          fatalError("waiting for \(label), menu \(rows().map { "\($0.title) \(live($0))" })")
        }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func press(_ name: String) {
      guard let id = find(name), host.performAccessiblePress(id) else { fatalError(name) }
    }
    until("two commands") { rows().map(\.title) == ["Clear", "plum"] && rows().allSatisfy(live) }
    guard window.toolbar?.items.contains(where: { $0.label == "Clear" }) == false
    else { fatalError("a command of the menu shows in the toolbar") }
    press("open")
    until("a sheet") {
      host.routeSheets.front?.sheetParent === window && !host.routeSheets.transitioning
        && find("keep") != nil
    }
    until("no command behind the sheet") { !rows().contains(where: live) }
    press("keep")
    // A new name alone does not make the toolbar anew.
    until("the new name behind the sheet") { rows().map(\.title) == ["Clear", "fig"] }
    press("close")
    until("live commands") { host.routeSheets.front == nil && rows().allSatisfy(live) }
    let fig = rows()[1]
    guard NSApp.sendAction(fig.action!, to: fig.target, from: fig) else { fatalError("no action") }
    until("the query") { find("echo").flatMap { host.snapshot?.text($0) } == "fig" }
  }
}
