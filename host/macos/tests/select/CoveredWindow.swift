extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let host = sessionView else { fatalError("missing app") }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date(timeIntervalSinceNow: 10)
      while !ready() {
        if Date() > limit { fatalError(label) }
        _ = RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.01))
      }
    }
    func press(_ name: String) {
      guard let id = host.nodeByTestId(name), host.performAccessiblePress(id) else {
        fatalError("cannot press \(name)")
      }
    }
    until("the first page") { host.nodeByTestId("kept-off") != nil }
    let window = host.window!
    window.layoutIfNeeded()
    func require(_ holds: Bool, _ message: String) {
      if !holds {
        FileHandle.standardError.write(Data(message.utf8))
        exit(1)
      }
    }
    func view(_ name: String) -> NSView { host.views[host.nodeByTestId(name)!]! }
    let check = (view("check") as! MacFormView).control as! NSButton
    let popup = (view("choice") as! SceneSelectView).popup
    require(check.canBecomeKeyView && window.makeFirstResponder(check), "checkbox cannot focus")
    require(window.firstResponder === check, "checkbox did not take focus")
    require(popup.title == "First", "initial choice was \(popup.title)")
    press("hold")
    until("inert controls") { check.refusesFirstResponder || !check.isEnabled }
    var failures = [String]()
    if check.isHiddenOrHasHiddenAncestor || check.visibleRect.isEmpty || !check.isEnabled
      || view("check").alphaValue != 1
    {
      failures.append("dimmed checkbox")
    }
    if window.firstResponder === check { failures.append("kept focus") }
    if check.canBecomeKeyView || popup.canBecomeKeyView { failures.append("tab stop") }
    if popup.title != "First" { failures.append("lost choice") }
    let label = view("label")
    let point = label.convert(NSPoint(x: label.bounds.maxX - 5, y: label.bounds.midY), to: nil)
    func mouse(_ type: NSEvent.EventType) -> NSEvent {
      NSEvent.mouseEvent(
        with: type, location: point, modifierFlags: [], timestamp: 0,
        windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
    }
    require((label as! SceneBoxView).acceptsPointerPress(at: point), "missed label at \(point)")
    label.mouseDown(with: mouse(.leftMouseDown))
    label.mouseUp(with: mouse(.leftMouseUp))
    if check.state != .off { failures.append("label toggled checkbox") }
    let center = NotificationCenter.default
    let token = center.addObserver(
      forName: NSPopUpButton.willPopUpNotification, object: popup, queue: nil
    ) { _ in fatalError("inert select opened its menu") }
    popup.performClick(nil)
    if popup.accessibilityPerformPress() { failures.append("accepted press") }
    center.removeObserver(token)
    require(failures.isEmpty, failures.joined(separator: ", "))
    press("settings")
    until("the second page") { host.nodeByTestId("load") != nil }
    press("load")
    until("a change under the second page") { host.nodeByTestId("late-off") != nil }
    for group in ["kept", "late"] {
      let button = host.nodeByTestId("\(group)-button")!
      precondition(!host.performAccessiblePress(button, shortcut: true), "covered shortcut")
      precondition(!host.performAccessiblePress(button), "covered accessibility press")
      for kind in ["select", "switch", "checkbox", "slider", "date", "time", "both"] {
        let name = "\(group)-\(kind)"
        let id = host.nodeByTestId(name)!
        let view = host.views[id]!
        let control = macFocusTargetView(view) as! NSControl
        let element: NSAccessibilityProtocol = control.cell ?? control
        precondition(control.isEnabled && view.alphaValue == 1, "dimmed \(name)")
        precondition(!element.isAccessibilityElement(), "exposed \(name)")
        precondition(
          control.refusesFirstResponder && !control.canBecomeKeyView, "focusable \(name)")
      }
    }
    press("back")
    until("the return") { host.nodeByTestId("load") == nil }

    var dead: [String] = []
    let names = [
      "select", "switch", "checkbox", "slider", "date", "time", "both", "field", "area", "button",
      "box", "tabs", "off",
    ]
    for name in ["kept", "late"].flatMap({ group in names.map { "\(group)-\($0)" } }) {
      guard let id = host.nodeByTestId(name), let view = host.views[id] else {
        fatalError("missing \(name)")
      }
      let target =
        MacTabStrip.inGroup(view) ?? macFocusTargetView((view as? MacFormView)?.control ?? view)
      let element: NSAccessibilityProtocol = (target as? NSControl)?.cell ?? target
      let works =
        (target as? NSControl)?.isEnabled ?? (target as? NSTextView)?.isEditable
        ?? !(target as! SceneBoxView).isDisabled
      let off = name.hasSuffix("off")
      if works == off || (view.alphaValue == 1) == off || !element.isAccessibilityElement() {
        dead.append("\(name) works \(works), alpha \(view.alphaValue)")
      }
      if let menu = target as? NSPopUpButton,
        menu.itemArray.map(\.isEnabled) != [true, true, false]
      {
        dead.append("\(name) offers \(menu.itemArray.filter(\.isEnabled).map(\.title))")
      }
      if let strip = target as? MacTabStrip, !strip.isEnabled(forSegment: 1) {
        dead.append("\(name) keeps a tab off")
      }
    }
    guard dead.isEmpty else {
      FileHandle.standardError.write(Data(dead.joined(separator: "\n").utf8))
      exit(1)
    }
  }
}
