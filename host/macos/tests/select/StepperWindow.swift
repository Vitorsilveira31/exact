extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let window, !window.isVisible, let host = sessionView, let scene = host.snapshot,
      let view = host.views.values.compactMap({ $0 as? SceneStepperView }).first,
      let cell = view.stepper.cell as? NSStepperCell,
      let lock = scene.order.first(where: { scene.name($0) == "Lock" })
    else { fatalError("missing stepper") }
    let stepper = view.stepper
    func check(_ value: Double, _ log: String) {
      let texts = scene.order.map { scene.text($0) }
      guard texts.contains("\(Int(value)): \(log)"), stepper.doubleValue == value else {
        fatalError("expected \(value) after \(log), got \(texts) and \(stepper.doubleValue)")
      }
    }
    guard view.frame.size == stepper.intrinsicContentSize else {
      fatalError("laid out \(view.frame.size), AppKit draws \(stepper.intrinsicContentSize)")
    }
    precondition(stepper.minValue == 5 && stepper.maxValue == 30 && stepper.increment == 5)
    precondition(!stepper.valueWraps && stepper.accessibilityLabel() == "New cards")
    check(10, "")
    _ = cell.accessibilityPerformIncrement()
    check(15, "15 ")
    _ = cell.accessibilityPerformDecrement()
    check(10, "15 10 ")
    precondition(view.setValueFromScript("28"))
    check(30, "15 10 30 ")
    _ = cell.accessibilityPerformIncrement()
    precondition(stepper.doubleValue == 30)
    precondition(host.performAccessiblePress(lock) && !stepper.isEnabled)
    precondition(host.performAccessiblePress(lock) && stepper.isEnabled)
    view.resetForRecycle(newId: 42)
    precondition(stepper.minValue == 0 && stepper.maxValue == 100 && stepper.increment == 1)
    view.updateBounds(
      ExactSceneFormControl(node: 42, flags: 4, value: 0.3, min: 0, max: 1, step: 0.1))
    _ = cell.accessibilityPerformDecrement()
    precondition(Float(stepper.doubleValue) == 0.2 && stepper.maxValue == 1)
  }
}
