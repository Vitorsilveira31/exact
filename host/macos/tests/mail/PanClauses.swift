extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong pan window")
    }
    let deadline = Date().addingTimeInterval(15)
    while !host.testIds.values.contains("photo") {
      precondition(Date() < deadline, "missing pan target")
      _ = RunLoop.main.run(mode: .default, before: deadline)
    }
    if !window.isKeyWindow { window.becomeKey() }
    func id(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    func drag(_ name: String, _ dx: CGFloat, _ dy: CGFloat, cancel: Bool = false) {
      let target = host.views[id(name)]!
      let boundary = name == "boundary"
      let origin = target.convert(
        NSPoint(x: 40, y: boundary ? target.bounds.maxY - 2 : 20), to: nil)
      precondition(host.contentHit(at: origin) === target, "missed \(name)")
      if boundary {
        let lift = NSPoint(x: origin.x, y: origin.y - dy)
        precondition(host.contentHit(at: lift) === host.views[id("sibling")])
      }
      func send(_ type: NSEvent.EventType, _ x: CGFloat, _ y: CGFloat) {
        window.sendEvent(
          NSEvent.mouseEvent(
            with: type, location: NSPoint(x: origin.x + x, y: origin.y - y), modifierFlags: [],
            timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
            context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseUp ? 0 : 0.5)!)
      }
      send(.leftMouseDown, 0, 0)
      if boundary {
        send(.leftMouseDragged, 0, dy)
        send(.leftMouseUp, 0, dy)
        return
      }
      send(.leftMouseDragged, 0, 10)
      send(.leftMouseDragged, dx, dy)
      send(.leftMouseDragged, 40, 120)
      send(.leftMouseDragged, 40, 190)
      if cancel { window.resignKey() }
      send(.leftMouseUp, 40, 190)
      if cancel { window.becomeKey() }
    }
    drag("photo", 44, 10)
    drag("photo", 0, 44, cancel: true)
    drag("photo", 0, 44)
    drag("mixed", 0, 44)
    drag("boundary", 0, 4)
    let limit = Date().addingTimeInterval(10)
    while (host.snapshot?.text(id("log")) ?? "").split(separator: " ").count < 4 && Date() < limit {
      RunLoop.main.run(until: Date().addingTimeInterval(0.01))
    }
    let log = host.snapshot?.text(id("log")) ?? ""
    let releases = log.split(separator: " ")
    func matches(_ item: Substring, _ clause: String, _ x: Double, _ y: Double) -> Bool {
      let values = item.split(separator: "/")
      guard values.count == 3, values[0] == clause,
        let dx = Double(values[1]), let dy = Double(values[2])
      else { return false }
      return abs(dx - x) < 0.001 && abs(dy - y) < 0.001
    }
    guard releases.count == 4, matches(releases[0], "1", -4, 180),
      matches(releases[1], "2", 40, 146), matches(releases[2], "1", 40, 180),
      matches(releases[3], "0", 0, 0)
    else { fatalError("unexpected releases \(log)") }
  }
}
