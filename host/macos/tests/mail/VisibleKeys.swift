extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing host")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func expect(_ keys: String) {
      let deadline = Date().addingTimeInterval(5)
      while find("keys").flatMap({ host.snapshot?.text($0) }) != keys {
        if Date() > deadline {
          let actual = find("keys").flatMap { host.snapshot?.text($0) }
          fatalError("expected \(keys), got \(actual ?? "none")")
        }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    expect("w0 w1 w2")
    guard let id = find("words"), let list = host.views[id] as? SceneScrollView else {
      fatalError("missing list")
    }
    for (offset, keys) in [(20, "w0 w1 w2"), (21, "w1 w2"), (20, "w0 w1 w2"), (0, "w0 w1 w2")] {
      list.contentView.scrollToPosition(CGPoint(x: 0, y: offset))
      list.reflectScrolledClipView(list.contentView)
      expect(keys)
    }
    for (button, keys) in [
      ("swap", "w0 x1 w2"), ("shorten", "w0 x1"), ("shorten", "w0 x1 w2"), ("grow", "w0 x1"),
    ] {
      guard let id = find(button), host.performAccessiblePress(id) else { fatalError(button) }
      expect(keys)
    }
  }
}
