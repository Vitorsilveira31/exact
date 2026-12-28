MainActor.assumeIsolated {
  if #available(macOS 26.1, *) {
    precondition(macShowsBorders() == AccessibilitySettings.showBordersEnabled)
    let name = AccessibilitySettings.showBordersEnabledStatusDidChangeNotification
    let calls = NSMutableArray()
    var observer = observeMacBorders { calls.add("changed") }
    precondition(observer != nil)
    func post(_ expected: Int) {
      let sent = DispatchSemaphore(value: 0)
      DispatchQueue.global().async {
        NotificationCenter.default.post(name: name, object: nil)
        sent.signal()
      }
      sent.wait()
      // The call reaches the main thread before this later one.
      let done = NSMutableArray()
      Task { @MainActor in done.add("done") }
      let deadline = Date().addingTimeInterval(5)
      while done.count == 0 && Date() < deadline {
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
      }
      precondition(done.count == 1 && calls.count == expected, "\(calls.count) calls")
    }
    post(1)
    post(2)
    observer = nil
    post(2)
  }
}
