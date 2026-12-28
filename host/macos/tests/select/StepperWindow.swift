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
    check(30, "15 10 30 ")
    // AppKit tracks the mouse only in a window that is on screen.
    window.orderBack(nil)
    /// Presses a half of the stepper, and lets go some repeats after the scene shows `value`.
    func hold(up: Bool, until value: Int, before log: String) {
      let point = stepper.convert(
        NSPoint(
          x: stepper.bounds.midX, y: stepper.bounds.height * (up == stepper.isFlipped ? 0.25 : 0.75)
        ),
        to: nil)
      @MainActor func post(_ type: NSEvent.EventType) {
        let event = NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: 1)!
        NSApp.postEvent(event, atStart: false)
      }
      let limit = Date(timeIntervalSinceNow: 20)
      var shown = 0
      let timer = Timer(timeInterval: 0.1, repeats: true) { _ in
        MainActor.assumeIsolated {
          guard Date() < limit else { fatalError("the stepper did not reach \(value)") }
          guard scene.order.contains(where: { scene.text($0).hasPrefix("\(value): ") }) else {
            return
          }
          shown += 1
          if shown == 1 { check(Double(value), log) }
          if shown == 6 { post(.leftMouseUp) }
        }
      }
      RunLoop.main.add(timer, forMode: .eventTracking)
      post(.leftMouseDown)
      let down = NSApp.nextEvent(
        matching: .leftMouseDown, until: limit, inMode: .default, dequeue: true)
      window.sendEvent(down!)
      timer.invalidate()
      guard shown == 6 else { fatalError("the hold ended after \(shown) looks at \(value)") }
    }
    func previews(_ count: Int) {
      let texts = scene.order.map { scene.text($0) }
      guard texts.contains("Previews \(count)") else { fatalError("\(count) in \(texts)") }
    }
    previews(3)
    hold(up: false, until: 5, before: "15 10 30 ")
    check(5, "15 10 30 5 ")
    previews(8)
    hold(up: true, until: 30, before: "15 10 30 5 ")
    check(30, "15 10 30 5 30 ")
    previews(13)
    precondition(host.performAccessiblePress(lock) && !stepper.isEnabled)
    precondition(host.performAccessiblePress(lock) && stepper.isEnabled)
    for (name, last, before) in [
      ("Uneven", "10000", "0"), ("Tenths", "0.3", "0.2"), ("Below zero", "0", "-0.1"),
    ] {
      let button = scene.order.first { scene.name($0) == name }!
      precondition(host.performAccessiblePress(button))
      func expect(_ value: String, _ log: String, _ count: Int) {
        let texts = scene.order.map { scene.text($0) }
        guard texts.contains("\(value): \(log)"), texts.contains("Previews \(count)") else {
          fatalError("\(name): expected \(value) after \(log), \(count) previews, got \(texts)")
        }
      }
      expect(last, "", 0)
      _ = cell.accessibilityPerformIncrement()
      expect(last, "", 0)
      _ = cell.accessibilityPerformDecrement()
      expect(before, "\(before) ", 1)
      _ = cell.accessibilityPerformIncrement()
      expect(last, "\(before) \(last) ", 2)
      guard stepper.doubleValue == stepper.maxValue else {
        fatalError("\(name) reaches \(stepper.maxValue)")
      }
    }
    view.resetForRecycle(newId: 42)
    precondition(stepper.minValue == 0 && stepper.maxValue == 100 && stepper.increment == 1)
    view.updateBounds(
      ExactSceneFormControl(node: 42, flags: 4, value: 0.3, min: 0, max: 1, step: 0.1))
    _ = cell.accessibilityPerformDecrement()
    guard stepper.doubleValue == 0.2 && stepper.maxValue == 1 else {
      fatalError("expected 0.2 of 1 after reuse, got \(stepper.doubleValue) of \(stepper.maxValue)")
    }
  }
}
