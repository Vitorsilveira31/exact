extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing app") }
    func find(_ name: String) -> UInt32 {
      guard let id = host.testIds.first(where: { $0.value == name })?.key
      else { fatalError("no \(name)") }
      return id
    }
    func pressed() -> String { host.snapshot?.text(find("pressed")) ?? "" }
    func until(_ value: String, _ label: String) {
      let deadline = Date().addingTimeInterval(4)
      while pressed() != value {
        if Date() > deadline { fatalError("\(label): '\(pressed())' is not '\(value)'") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
      }
    }
    let texts = ["chapter", "all", "hide"]
    for (index, name) in texts.enumerated() {
      guard host.performAccessiblePress(find(name)) else { fatalError("\(name) takes no press") }
      until(String("cah".prefix(index + 1)), "VoiceOver press on \(name)")
    }

    guard let story = host.views[find("story")] else { fatalError("no paragraph") }
    let start = story.convert(NSPoint(x: 4, y: story.bounds.midY), to: nil)
    precondition(host.contentHit(at: start) !== host.views[find("chapter")])
    for (index, name) in texts.enumerated() {
      let view = host.views[find(name)]!
      let frame = window.convertFromScreen(view.accessibilityFrame())
      let point = NSPoint(x: frame.minX + 6, y: frame.midY)
      guard host.contentHit(at: point) === view else { fatalError("\(name) is not at \(frame)") }
      func mouse(_ type: NSEvent.EventType) -> NSEvent {
        NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseUp ? 0 : 0.5)!
      }
      view.mouseDown(with: mouse(.leftMouseDown))
      view.mouseUp(with: mouse(.leftMouseUp))
      until("cah" + "cah".prefix(index + 1), "click on \(name)")
    }

    window.makeFirstResponder(host)
    var stops: [String] = []
    for _ in 0..<4 {
      let from = window.firstResponder as? NSView ?? host
      guard host.traverseContent(from: from, forward: true),
        let id = host.activeFocusedMacNodeId(), let name = host.testIds[id]
      else { break }
      stops.append(name)
    }
    guard stops == ["first"] + texts else { fatalError("Tab stops at \(stops)") }
    window.makeFirstResponder(host.views[find("chapter")])
    window.sendEvent(
      NSEvent.keyEvent(
        with: .keyDown, location: .zero, modifierFlags: [],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, characters: "\r", charactersIgnoringModifiers: "\r", isARepeat: false,
        keyCode: 36)!)
    until("cahcahc", "Return on the focused link")
  }
}
