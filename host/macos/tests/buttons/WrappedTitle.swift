extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    window.layoutIfNeeded()
    // A release build drops the message of `precondition`.
    func check(_ passed: Bool, _ message: String) {
      if !passed { fatalError(message) }
    }
    func face(_ name: String) -> MacButtonFace {
      guard let id = host.testIds.first(where: { $0.value == name })?.key,
        let face = host.views[id]?.subviews.compactMap({ $0 as? MacButtonFace }).first
      else { fatalError("\(name) is no native button") }
      return face
    }
    /// The size of the title in lines no wider than the button leaves it.
    func words(_ face: MacButtonFace) -> (room: NSRect, needed: NSSize) {
      let room = face.cell.titleRect(forBounds: face.bounds)
      let offer = NSSize(width: face.cell.wraps ? room.width : 4096, height: 4096)
      let needed = face.cell.attributedTitle.boundingRect(
        with: offer, options: [.usesLineFragmentOrigin]
      ).size
      print("WrappedTitle \(face.bounds) \(room) \(needed) \(face.cell.bezelStyle.rawValue)")
      return (room, needed)
    }
    /// Whether the whole title is drawn inside the button.
    func holdsTitle(_ name: String) -> Bool {
      let face = face(name)
      let (room, needed) = words(face)
      return needed.width <= room.width + 0.5 && needed.height <= face.bounds.height - 4
    }
    let line = face("short").bounds.height
    // A push button keeps one line, and an ellipsis ends the title that does not fit.
    for name in ["ltr", "rtl", "prominent", "nowrap", "clamp", "second"] {
      let face = face(name)
      check(face.bounds.size == NSSize(width: 160, height: line), "\(name): \(face.bounds)")
      check(face.cell.lineBreakMode == .byTruncatingTail, "\(name) has no ellipsis")
      check(!holdsTitle(name), "\(name) fits, so it shows nothing")
    }
    // Without a width of its own, the button is as wide as its title.
    check(holdsTitle("short") && holdsTitle("natural"), "a button cuts its title")
    check(face("natural").bounds.height == line, "natural: \(face("natural").bounds)")
    // `white-space="normal"` asks for more lines.
    let normal = face("normal")
    check(normal.bounds.width == 160 && normal.bounds.height > line + 5, "\(normal.bounds)")
    check(holdsTitle("normal"), "normal cuts its title")
    check(face("height").bounds.height == 34, "height: \(face("height").bounds)")
  }
}
