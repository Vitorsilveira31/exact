extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func view(_ name: String) -> NSView? {
      host.testIds.first { $0.value == name }.flatMap { host.views[$0.key] }
    }
    func value() -> String? { view("boxes")?.accessibilityValue() as? String }
    func shown() -> String? {
      host.testIds.first { $0.value == "shown" }.flatMap { host.snapshot?.text($0.key) }
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline {
          fatalError("waiting for \(label): \(value() ?? "-"), \(shown() ?? "-")")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func check(_ ok: Bool, _ what: String) {
      if !ok { fatalError("\(what): \(value() ?? "-"), \(shown() ?? "-")") }
    }
    func press(_ name: String) {
      check(view(name)?.accessibilityPerformPress() == true, name)
    }

    until("the spinbutton") { value() == "2 boxes" }
    let boxes = view("boxes")!
    check(boxes.accessibilityRole() == .incrementor && boxes.isAccessibilityElement(), "role")
    check(boxes.accessibilityLabel() == "Boxes", "name")
    check(boxes.accessibilityChildren()?.isEmpty == true, "the text inside is a second stop")
    check(boxes.accessibilityCustomActions()?.map(\.name) == ["Reset"], "actions")
    let focus = window.firstResponder
    check(boxes.accessibilityPerformIncrement(), "increase")
    until("the first step") { value() == "3" && shown() == "3" }
    check(boxes.accessibilityPerformDecrement(), "decrease")
    until("the step back") { value() == "2 boxes" && shown() == "2" }
    check(window.firstResponder === focus, "an adjustment moved the focus")

    press("lock")
    until("the lock") { !boxes.isAccessibilityEnabled() }
    check(!boxes.accessibilityPerformIncrement(), "a disabled spinbutton moved")
    check(value() == "2 boxes", "a disabled spinbutton lost its value")

    let size = view("size")!
    check(size.accessibilityRole() == .incrementor, "second role")
    check(size.accessibilityValue() as? String == "Small", "text without a number")
    press("flatten")
    until("the group") { view("size")?.accessibilityRole() == .group }
    let group = view("size")!
    check(group.accessibilityValue() == nil && !group.accessibilityPerformIncrement(), "group")
    window.orderOut(nil)
  }
}
