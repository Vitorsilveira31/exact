extension ExactMacAppDelegate {
  // The views of the fixture check the layout themselves and report once it is right.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let host = sessionView else { fatalError("Missing window") }
    func seen() -> String? {
      host.testIds.first { $0.value == "seen" }.flatMap { host.snapshot?.text($0.key) }
    }
    let deadline = Date().addingTimeInterval(15)
    while seen() != "visible" {
      if Date() > deadline { fatalError("The views did not reach their sizes and baselines") }
      RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
    }
  }
}
