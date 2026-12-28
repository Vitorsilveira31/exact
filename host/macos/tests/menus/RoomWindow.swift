extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let host = sessionView, let windows = windowRegistryStorage as? MacWindowRegistry
    else { fatalError("missing app") }
    func find(_ name: String, in host: SessionView) -> UInt32? {
      host.testIds.first { $0.value == name }?.key
    }
    func check(_ window: String, _ host: SessionView) {
      let place = find("next", in: host).flatMap { host.views[$0]?.frame }
      let button = find("item", in: host).flatMap { host.views[$0] }
      guard place?.minY == 28, button?.isHidden == true else {
        fatalError(
          "\(window): text at \(String(describing: place)), hidden \(String(describing: button?.isHidden))"
        )
      }
    }
    guard let item = find("item", in: host),
      let status = (host.menuHostStorage as? MacMenuHost)?.statusStorage as? MacStatusItems,
      let button = status.items[item]?.button, button.title == "Item"
    else { fatalError("no status item") }
    check("first window", host)
    button.performClick(nil)
    let deadline = Date().addingTimeInterval(10)
    var second: SessionView?
    while second.flatMap({ find("next", in: $0) }) == nil {
      guard Date() < deadline else { fatalError("no second window") }
      _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      second = windows.findWindow(sessionId: 2, targetId: nil)?.sessionView
    }
    check("second window", second!)
    guard !hasMacStatusItems(second!), hasMacStatusItems(host) else {
      fatalError("the second window placed an item")
    }
  }
}
