extension ExactMacAppDelegate {
  /// Clicks each line of a button whose words wrap inside a shaped paragraph.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func arrive(_ count: String) {
      let limit = Date().addingTimeInterval(8)
      while find("count").flatMap({ host.snapshot?.text($0) }) != count {
        if Date() > limit { fatalError("count \(count) did not arrive") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      window.layoutIfNeeded()
    }
    arrive("0")
    guard let line = host.views[find("line")!] as? MacGlyphTextView,
      let story = host.views[find("story")!] as? SceneLinkTextView
    else { fatalError("expected a shaped paragraph with a button") }
    let start = "Read the ".utf8.count
    let words = line.document.selectionRects(for: start..<start + "whole long story".utf8.count)
    if words.count < 2 { fatalError("the button does not wrap: \(words)") }
    let box = words.reduce(NSRect.null) { $0.union($1) }
    let frame = window.convertFromScreen(story.accessibilityFrame())
    if !line.convert(box, to: nil).insetBy(dx: -1, dy: -1).contains(frame) || frame.isEmpty {
      fatalError("the button is at \(frame)")
    }
    func hit(_ point: NSPoint) -> NSView? {
      line.superview.flatMap { line.hitTest($0.convert(point, from: line)) }
    }
    if hit(NSPoint(x: 4, y: words[0].midY)) !== line { fatalError("plain words lost their text") }
    for (i, word) in words.enumerated() {
      let point = NSPoint(x: word.midX, y: word.midY)
      guard hit(point) === story else { fatalError("no button in line \(i)") }
      for type in [NSEvent.EventType.leftMouseUp, .leftMouseDown].reversed() {
        let event = NSEvent.mouseEvent(
          with: type, location: line.convert(point, to: nil), modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
        type == .leftMouseDown ? story.mouseDown(with: event) : story.mouseUp(with: event)
      }
      arrive("\(i + 1)")
    }
  }
}
