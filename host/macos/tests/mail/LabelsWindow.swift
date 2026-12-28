import QuartzCore

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else {
      fatalError("missing search window")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView? { find(name).flatMap { host.views[$0] } }
    func wait(_ name: String) {
      let deadline = Date().addingTimeInterval(8)
      while view(name) == nil {
        if Date() > deadline { fatalError("waiting for \(name)") }
        RunLoop.main.run(mode: .default, before: deadline)
      }
      window.displayIfNeeded()
    }
    window.alphaValue = 0
    window.orderFront(nil)
    defer { window.orderOut(nil) }
    window.setContentSize(NSSize(width: 480, height: 600))
    wait("center")
    let center = view("center")!
    var root = center.layer!
    while let parent = root.superlayer { root = parent }
    root.speed = 0
    root.timeOffset = 100
    func edge(_ view: NSView, displayed: Bool) -> CGPoint {
      let layer = view.layer!
      let frame = displayed ? layer.presentation()!.frame : layer.frame
      precondition(frame.size == layer.bounds.size)
      let x = rtl ? frame.maxX : frame.minX
      let parent = view.superview!
      precondition(parent.isFlipped)
      return parent.convert(CGPoint(x: x, y: frame.midY), to: host)
    }
    func close(_ a: CGPoint, _ b: CGPoint) -> Bool {
      abs(a.x - b.x) < 1 && abs(a.y - b.y) < 1
    }
    CATransaction.flush()
    let start = edge(center, displayed: false)
    precondition(host.performAccessiblePress(find("toggle")!))
    wait("leading")
    let leading = view("leading")!
    precondition(view("center") == nil && (center === leading || center.window == nil))
    precondition(host.focusMacNodeById(find("query")!, notifyEngine: true))
    let end = edge(leading, displayed: false)
    precondition(abs(end.x - start.x) > 80 && abs(end.y - start.y) > 80)
    CATransaction.flush()
    let reduced = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
    let first = edge(leading, displayed: true)
    precondition(close(first, reduced ? end : start), "start \(start) first \(first) end \(end)")
    root.timeOffset += 0.15
    CATransaction.flush()
    let middle = edge(leading, displayed: true)
    if reduced {
      precondition(middle == end)
      return
    }
    precondition(middle.x > min(start.x, end.x) + 1 && middle.x < max(start.x, end.x) - 1)
    precondition(host.performAccessiblePress(find("toggle")!))
    wait("center")
    CATransaction.flush()
    let back = view("center")!
    precondition(close(edge(back, displayed: true), middle))
    root.timeOffset += 0.15
    CATransaction.flush()
    let reverse = edge(back, displayed: true)
    precondition(reverse.x > min(start.x, middle.x) && reverse.x < max(start.x, middle.x))
    MacTransitions.reset(back)
    CATransaction.flush()
    precondition(close(edge(back, displayed: true), start), "recycled label kept moving")
    precondition(back.layer!.presentation()!.zPosition == back.layer!.zPosition)
    precondition(host.performAccessiblePress(find("restore")!))
    wait("leading")
    CATransaction.flush()
    precondition(close(edge(view("leading")!, displayed: true), end), "restore animated")
  }
}
