extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    /// The cell is what VoiceOver finds.
    func cell(_ name: String) -> NSCell? {
      let view = host.testIds.first { $0.value == name }.flatMap { host.views[$0.key] }
      return (view as? MacFormView)?.control.cell.flatMap { $0.isAccessibilityElement() ? $0 : nil }
    }
    func spoken(_ name: String) -> String? { cell(name)?.accessibilityValueDescription() }
    func reads(_ name: String) -> String {
      "\(name) at \(cell(name)?.doubleValue ?? -1) reads \(spoken(name) ?? "its number")"
    }
    func until(_ name: String, _ number: Double, _ text: String?) {
      let deadline = Date().addingTimeInterval(8)
      while cell(name)?.doubleValue != number || spoken(name) != text {
        if Date() > deadline { fatalError("\(reads(name)), not \(text ?? "its number")") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    /// VoiceOver may read the control before the engine answers. It never hears the old text.
    func step(_ name: String, _ number: Double, _ old: String) {
      _ = cell(name)?.accessibilityPerformIncrement()
      guard cell(name)?.doubleValue == number, spoken(name) != old
      else { fatalError(reads(name)) }
    }
    until("page", 2, "2 of 5")
    step("page", 3, "2 of 5")
    until("page", 3, "3 of 5")
    until("cups", 1, "1 cup")
    step("cups", 2, "1 cup")
    until("cups", 2, "2 cups")
    until("plain", 2, nil)
    let quiet = host.testIds.first { $0.value == "quiet" }.flatMap { host.views[$0.key] }
    guard quiet?.accessibilityPerformPress() == true else { fatalError("the button did not press") }
    until("page", 3, nil)
    window.orderOut(nil)
  }
}
