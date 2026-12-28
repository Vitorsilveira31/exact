extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func view(_ name: String) -> NSView {
      guard
        let view = host.testIds.first(where: { $0.value == name }).flatMap({ host.views[$0.key] })
      else { fatalError("no \(name)") }
      return view
    }
    func element(_ name: String) -> any NSAccessibilityProtocol {
      let target = macFocusTargetView(view(name))
      guard
        let element = NSAccessibility.unignoredDescendant(of: target)
          as? any NSAccessibilityProtocol
      else { fatalError("\(name) is no element") }
      return element
    }
    func names(_ name: String) -> [String] { element(name).accessibilityUserInputLabels() ?? [] }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline {
          fatalError("no \(label): \(names("play")), \(names("clear")), \(names("next"))")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func press(_ name: String) {
      if !view(name).accessibilityPerformPress() { fatalError("press \(name)") }
    }

    until("the names in order") {
      host.testIds.values.contains("presses")
        && names("play") == ["Play pronunciation", "Listen, now: 100%", "もう一度"]
    }
    precondition(names("clear") == ["Plain names"])
    precondition(!names("next").contains("Plain names"))
    let plain = names("next")
    precondition(element("play").accessibilityLabel() == "Play pronunciation")
    precondition(element("play").accessibilityHelp() == "Word audio")
    precondition(element("clear").accessibilityHelp() == nil)

    press("play")
    until("the names of the other state") { names("play") == ["Stop"] }
    precondition(element("play").accessibilityLabel() == "Stop")
    precondition(element("play").accessibilityHelp() == "Word audio")
    until("one press") { view("presses").accessibilityValue() as? String == "1 presses" }

    press("clear")
    until("the removal") { names("play") == plain }
    precondition(element("play").accessibilityLabel() == "Stop")
    precondition(element("play").accessibilityHelp() == "Word audio")
    precondition(names("clear") == ["Plain names"])
    window.orderOut(nil)
  }
}
