import GameController

private final class GameButtons { var changes = 0 }

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, let menu = NSApp.mainMenu else {
      fatalError("missing window")
    }
    defer { window.orderOut(nil) }
    let full = GCController.withExtendedGamepad()
    let small = GCController.withMicroGamepad()
    // A game reads the small controller on a queue of its own.
    let game = GameButtons()
    let delivery = DispatchQueue(label: "game")
    small.handlerQueue = delivery
    full.handlerQueue = delivery
    small.physicalInputProfile.buttons[GCInputButtonX]!.pressedChangedHandler = { _, _, _ in
      game.changes += 1
    }
    func node(_ name: String) -> UInt32 {
      guard let id = host.testIds.first(where: { $0.value == name })?.key else {
        fatalError("missing \(name)")
      }
      return id
    }
    func expect(_ log: String, _ press: () -> Void) {
      press()
      // The controller calls its handler on delivery, which forwards the event to main.
      delivery.sync {}
      var drained = false
      DispatchQueue.main.async { drained = true }
      let deadline = Date().addingTimeInterval(5)
      while !drained && Date() < deadline { _ = RunLoop.main.run(mode: .default, before: deadline) }
      precondition(drained)
      let heard = host.snapshot?.text(node("log")) ?? "nothing"
      if heard != log { fatalError("\(heard) instead of \(log)") }
    }
    func press(_ controller: GCController, _ button: String) {
      let input = controller.physicalInputProfile.buttons[button]!
      input.setValue(1)
      input.setValue(0)
    }
    func press(_ controller: GCController, x: Float, y: Float) {
      let pad = controller.physicalInputProfile.dpads[GCInputDirectionPad]!
      pad.setValueForXAxis(x, yAxis: y)
      pad.setValueForXAxis(0, yAxis: 0)
    }

    func hints(_ expected: String) {
      let deadline = Date(timeIntervalSinceNow: 5)
      while host.snapshot?.text(node("hints")) != expected {
        precondition(Date() < deadline, "missing hints \(expected)")
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
      precondition(host.snapshot?.text(node("log")) == "-")
    }
    let center = NotificationCenter.default
    let initial = GCController.controllers()
    func has(_ button: String) -> Bool {
      initial.contains { $0.physicalInputProfile.buttons[button] != nil }
    }
    hints(has(GCInputButtonA) ? (has(GCInputButtonB) ? "AB" : "A") : "-")
    for controller in initial {
      center.post(name: .GCControllerDidDisconnect, object: controller)
    }
    hints("-")
    center.post(name: .GCControllerDidConnect, object: small)
    hints("A")
    center.post(name: .GCControllerDidConnect, object: full)
    hints("AB")
    center.post(name: .GCControllerDidDisconnect, object: full)
    hints("A")
    center.post(name: .GCControllerDidDisconnect, object: small)
    hints("-")
    for controller in [full, small, full] {
      center.post(name: .GCControllerDidConnect, object: controller)
    }
    hints("AB")
    if window.isKeyWindow { window.resignKey() }
    expect("-") { press(full, GCInputButtonA) }
    if !window.isKeyWindow { window.becomeKey() }
    expect("-G") { press(full, GCInputButtonA) }
    expect("-GA") { press(small, GCInputButtonX) }
    if game.changes != 2 { fatalError("the game heard \(game.changes) changes") }
    expect("-GAA") { press(small, x: -1, y: 0) }
    expect("-GAAU") { press(full, GCInputLeftShoulder) }
    expect("-GAAU") { press(full, GCInputRightTrigger) }

    // The menu shows the first key that a keyboard has.
    let undo = menu.items.compactMap(\.submenu).flatMap(\.items).first { $0.title == "Undo grade" }
    precondition(undo?.keyEquivalent == "u" && undo?.keyEquivalentModifierMask == .command)

    window.makeFirstResponder(host.views[node("note")]!)
    precondition(window.firstResponder is NSTextView)
    expect("-GAAU") { press(full, GCInputButtonA) }
    window.makeFirstResponder(host)
    expect("-GAAUG") { press(full, GCInputButtonA) }

    let shoulder = full.physicalInputProfile.buttons[GCInputRightShoulder]!
    let next = full.physicalInputProfile.buttons[GCInputButtonY]!
    expect("-GAAUGR") { next.setValue(1) }
    expect("-GAAUGR") { next.setValue(0) }
    expect("-GAAUGR+") { shoulder.setValue(1) }
    expect("-GAAUGR+-") {
      center.post(name: NSApplication.didResignActiveNotification, object: NSApp)
    }
    expect("-GAAUGR+-") { shoulder.setValue(0) }
    expect("-GAAUGR+-+") { shoulder.setValue(1) }
    expect("-GAAUGR+-+") { center.post(name: .GCControllerDidDisconnect, object: small) }
    expect("-GAAUGR+-+-") { center.post(name: .GCControllerDidDisconnect, object: full) }
    center.post(name: .GCControllerDidConnect, object: full)
    expect("-GAAUGR+-+-") { shoulder.setValue(0) }
    let trigger = full.physicalInputProfile.buttons[GCInputLeftTrigger]!
    expect("-GAAUGR+-+-") { trigger.setValue(1) }
    window.resignKey()
    let log = "-GAAUGR+-+-GamepadLeftTrigger"
    expect(log) { trigger.setValue(0) }
    window.becomeKey()
    let captured = log + "GamepadMenu"
    expect(captured) { press(full, GCInputButtonMenu) }
    expect(captured + "+") { shoulder.setValue(1) }
    precondition(host.performAccessiblePress(node("options")))
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.3))
    expect(captured + "+-") { shoulder.setValue(0) }
    expect(captured + "+-D") { press(full, GCInputButtonB) }
    expect(captured + "+-D") { press(full, GCInputButtonA) }
  }
}
