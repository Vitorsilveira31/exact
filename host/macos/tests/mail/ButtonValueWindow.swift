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
    func values() -> [String?] {
      ["edit", "meaning", "save", "next"].map { element($0).accessibilityValue() as? String }
    }
    func until(_ label: String, _ expected: [String?]) {
      let deadline = Date().addingTimeInterval(8)
      while values() != expected {
        if Date() > deadline { fatalError("no \(label): \(values())") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      let names = ["edit", "meaning", "save", "next"].map { element($0).accessibilityLabel() }
      precondition(names == ["Edit reading for 生", "Edit meaning", "Save", "Next"], "\(names)")
      precondition(element("edit").accessibilityRole() == .button)
    }
    func press(_ name: String) {
      if !view(name).accessibilityPerformPress() { fatalError("press \(name)") }
    }

    let deadline = Date().addingTimeInterval(8)
    while !host.testIds.values.contains("next") {
      if Date() > deadline { fatalError("missing reading buttons") }
      _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
    }
    until("first values", ["せい", "raw", "Draft", nil])
    press("edit")
    until("new value", ["なま, 100%", nil, "Draft", nil])
    press("edit")
    until("removal", [nil, nil, "Draft", nil])
    press("save")
    until("words of the spinner", [nil, nil, "Saving", nil])
    press("save")
    until("value after the spinner", [nil, nil, "Draft", nil])
    guard let button = view("save") as? SceneControlView else { fatalError("missing Save") }
    button.resetForRecycle(newId: 0)
    if button.accessibilityValue() != nil { fatalError("recycled button kept Draft") }
    window.orderOut(nil)
  }
}
