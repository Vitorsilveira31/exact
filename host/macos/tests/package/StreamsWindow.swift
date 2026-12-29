extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let original = window else { fatalError("Missing window") }
    var host: SessionView {
      precondition(window === original)
      return sessionView!
    }
    func texts() -> [String] {
      ["list", "count", "seen"].compactMap { id in
        host.testIds.first { $0.value == id }.flatMap { host.snapshot?.text($0.key) }
      }
    }
    func expect(_ expected: String...) {
      let deadline = Date().addingTimeInterval(15)
      while !Set(expected).isSubset(of: texts()) {
        if Date() > deadline { fatalError("Expected \(expected), got \(texts())") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func press(_ label: String) {
      func find(_ view: NSView) -> NSView? {
        view.accessibilityLabel() == label && view.accessibilityRole() == .button
          ? view : view.subviews.lazy.compactMap(find).first
      }
      guard let button = find(host), button.accessibilityPerformPress() else {
        fatalError("Cannot press \(label)")
      }
    }
    STEPS
  }
}
