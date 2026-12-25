extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let host = sessionView, let window else { fatalError("no window") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView? { find(name).flatMap { host.views[$0] } }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        guard Date() < deadline else { fatalError("waiting for \(label)") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func press(_ name: String) {
      guard let id = find(name), host.performAccessiblePress(id) else {
        fatalError("press \(name)")
      }
    }
    func field(_ y: CGFloat = 0) -> NSTextField {
      NSTextField(frame: NSRect(x: 0, y: y, width: 160, height: 24))
    }
    func tab(in owner: NSWindow, backward: Bool = false) -> String {
      let event =
        NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: backward ? .shift : [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: owner.windowNumber,
          context: nil, characters: backward ? "\u{19}" : "\t",
          charactersIgnoringModifiers: backward ? "\u{19}" : "\t", isARepeat: false, keyCode: 48)!
      if owner !== window, owner === view("popover")?.window {
        // An app in the background gives the keys of a popover to no window.
        prepareMacNativeTab(host, event)
        owner.sendEvent(event)
      } else {
        NSApp.sendEvent(event)
      }
      let responder = owner.firstResponder
      if let box = responder as? SceneBoxView { return host.testIds[box.nodeId] ?? "unnamed" }
      if let editor = responder as? NSTextView, let owner = editor.delegate as? NSTextField {
        return owner.stringValue
      }
      return responder.map { "\(type(of: $0))" } ?? "nothing"
    }
    until("mount") { host.firstFrameTime != nil }

    // A module outside the Tab order, with two controls of its own.
    guard let aside = view("aside") as? SceneNativeViewContainer,
      let menu = aside.instance as? MenuMarker
    else { fatalError("no module") }
    let module = menu.view
    let (upper, lower) = (field(), field(30))
    (upper.stringValue, lower.stringValue) = ("upper", "lower")
    module.addSubview(upper)
    module.addSubview(lower)
    (upper.nextKeyView, lower.nextKeyView) = (lower, nil)
    for named in [false, true] {
      menu.page = named ? upper : nil
      for (origin, backward, stop) in [
        (lower, false, "three"), (upper, true, "two"), (upper, false, "lower"),
        (lower, true, "upper"),
      ] {
        precondition(window.makeFirstResponder(origin))
        let reached = tab(in: window, backward: backward)
        guard reached == stop else {
          fatalError(
            "Tab \(backward ? "back " : "")from \(origin.stringValue) reached \(reached), \(named)")
        }
      }
    }

    // The buttons beside a module change while its field has the focus.
    for place in ["sheet", "glass", "popover"] {
      press("ask-\(place)")
      until(place) { view("\(place)-module")?.window.map { $0 !== window && $0.isVisible } == true }
      guard let container = view("\(place)-module") as? SceneNativeViewContainer,
        let marker = container.instance as? MenuMarker, let owner = container.window
      else { fatalError("no module in the \(place)") }
      let inner = field()
      inner.stringValue = "inner"
      marker.view.addSubview(inner)
      marker.page = inner
      precondition(owner.makeFirstResponder(inner))
      let before = tab(in: owner)
      guard before == "\(place)-old" else { fatalError("\(place): Tab reached \(before)") }
      precondition(owner.makeFirstResponder(inner))
      press("\(place)-old")
      until("new button") { find("\(place)-new") != nil }
      let after = tab(in: owner)
      guard after == "\(place)-new" else { fatalError("\(place): then Tab reached \(after)") }
      let back = tab(in: owner, backward: true)
      guard back == "inner" else { fatalError("\(place): Shift-Tab reached \(back)") }
      guard let beside = view("\(place)-aside") as? SceneNativeViewContainer else {
        fatalError("no module beside")
      }
      let outer = field()
      outer.stringValue = "outer"
      beside.instance?.view.addSubview(outer)
      for (backward, stop) in [(false, "last"), (true, "new"), (false, "last")] {
        precondition(owner.makeFirstResponder(outer))
        let reached = tab(in: owner, backward: backward)
        guard reached == "\(place)-\(stop)" else { fatalError("\(place): out to \(reached)") }
      }
      let past = tab(in: owner, backward: true)
      guard past == "\(place)-new" else { fatalError("\(place): past the module to \(past)") }
      requestCloseTopmostAppDialog(host)
      until("closed \(place)") { macInputWindow(host) === window }
    }
  }
}
