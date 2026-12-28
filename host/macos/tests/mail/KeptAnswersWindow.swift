extension ExactMacAppDelegate {
  /// The word in `case` names the window that signs out. `result` tells what the next launch reads.
  @MainActor func exerciseWindow() {
    let signsOut = try! String(contentsOfFile: "case", encoding: .utf8)
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let first = window, let host = sessionView, macCoreOffMain == expectsWorker,
      let windows = windowRegistryStorage as? MacWindowRegistry
    else { fatalError("missing window or wrong owner") }
    func text(_ name: String, in view: SessionView) -> String? {
      view.testIds.first { $0.value == name }.flatMap { view.snapshot?.text($0.key) }
    }
    func press(_ name: String, in view: SessionView) {
      guard let node = view.testIds.first(where: { $0.value == name })?.key,
        view.performAccessiblePress(node)
      else { fatalError("press \(name) refused") }
    }
    func stored(_ word: String) -> Bool {
      MacTransportHost.readKeptData()?.range(of: Data(word.utf8)) != nil
    }
    func holds(within seconds: Double, _ ready: () -> Bool) -> Bool {
      let deadline = Date().addingTimeInterval(seconds)
      while !ready() {
        if Date() > deadline { return false }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
      return true
    }
    func until(_ label: String, _ ready: () -> Bool) {
      guard holds(within: 12, ready) else { fatalError("waiting for \(label)") }
    }
    until("stored answers") { stored("Ann's letter") && stored("news ") }
    var view = host
    if signsOut != "only" {
      press("open", in: host)
      until("second window") {
        guard let other = windows.findWindow(sessionId: 2, targetId: nil)?.sessionView else {
          return false
        }
        view = other
        return text("letter", in: other) == "Ann's letter" && text("paper", in: other) != "none"
      }
    }
    if signsOut == "last" { first.close() }
    press("out", in: view)
    until("sign-out") { text("page", in: view) == "login" }
    var result = holds(within: 2) { !stored("Ann's letter") } ? "deleted" : "left"
    if signsOut == "second" {
      // The main window writes its whole image when an answer arrives.
      let before = text("paper", in: host)
      press("again", in: host)
      until("another answer") { text("paper", in: host) != before }
      until("its image") { text("paper", in: host).map(stored) == true }
      result += stored("Ann's letter") ? ", brought back" : ", stays away"
    }
    try! Data(result.utf8).write(to: URL(fileURLWithPath: "result"))
  }
}
