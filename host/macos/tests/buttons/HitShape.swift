extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing app") }
    window.layoutIfNeeded()
    func view(_ name: String) -> NSView {
      guard let id = host.testIds.first(where: { $0.value == name })?.key, let view = host.views[id]
      else { fatalError("no \(name)") }
      return view
    }
    func hit(_ name: String, _ x: CGFloat, _ y: CGFloat) -> NSView? {
      host.contentHit(at: view(name).convert(NSPoint(x: x, y: y), to: nil))
    }
    for (x, y) in [(32.0, 32.0), (32, 3), (3, 32)] {
      precondition(hit("round", x, y) === view("round"), "\(x), \(y) is inside the circle")
    }
    // The corners of the square are outside the circle, and belong to the button below it.
    for (x, y) in [(3.0, 3.0), (61, 3), (3, 61), (61, 61)] {
      precondition(hit("round", x, y) === view("under"), "\(x), \(y) is outside the circle")
    }
    precondition(hit("wide", 120, 22) === view("wide"), "the gap between two texts takes a press")
  }
}
