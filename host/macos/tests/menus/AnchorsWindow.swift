extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    let window = window!
    let host = sessionView!
    defer { window.orderOut(nil) }
    let background = ProcessInfo.processInfo.arguments.contains("--exact-background")
    var frames = ""
    func check(_ holds: Bool, _ label: @autoclosure () -> String) {
      if !holds { fatalError("\(label())\n\(frames)") }
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        guard Date() < deadline else { fatalError("\(label)\n\(frames)") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    until("first frame") { host.firstFrameTime != nil && (background || window.isVisible) }
    let dialogs = host.dialogHostStorage as! MacDialogHost
    func id(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    window.center()
    func screen(_ view: NSView, _ rect: NSRect) -> NSRect {
      view.window!.convertToScreen(view.convert(rect, to: nil))
    }
    /// A box that only lays out its children has no view.
    func frame(_ name: String) -> NSRect {
      if let view = host.views[id(name)] { return screen(view, view.bounds) }
      let place = host.placement(id(name), in: host.snapshot!)
      return screen(place.parent, place.frame)
    }
    func press(_ name: String) { check(host.performAccessiblePress(id(name)), "press \(name)") }
    func opened(_ name: String) -> Bool {
      let content = host.views[id(name)]
      return background
        ? content?.window != nil && dialogs.isOpenDialog(id(name))
        : content?.window !== window && content?.window?.isVisible == true
    }
    func side(_ panel: NSRect, _ box: NSRect) -> String {
      if panel.minX >= box.maxX { return "right" }
      if panel.maxX <= box.minX { return "left" }
      if panel.minY >= box.maxY { return "top" }
      return panel.maxY <= box.minY ? "bottom" : "overlap"
    }
    func stands(_ expected: String, _ panel: String, at box: String) {
      let label = "\(panel) \(expected) of \(box)"
      until(label) {
        let (p, a) = (frame(panel), frame(box))
        frames += "\(label): panel \(p) box \(a)\n"
        let centred =
          expected == "top" || expected == "bottom" ? abs(p.midX - a.midX) : abs(p.midY - a.midY)
        return side(p, a) == expected && centred < 2
      }
    }
    func close(_ panel: String) {
      dialogs.dismissDialog(id(panel), notifyClose: true)
      until("\(panel) closed") { !dialogs.isOpenDialog(id(panel)) }
    }
    check(host.views[id("field")] == nil && host.views[id("row-A")] != nil, "views of the boxes")
    for direction in ["right", "left"] {
      let button = host.views[id("choose")]!
      check(window.makeFirstResponder(button), "first responder")
      press("choose")
      until("calendar") { opened("calendar") }
      stands("bottom", "calendar", at: "field")
      let height = frame("field").height
      press("grow")
      until("grown") { frame("field").height != height }
      stands("bottom", "calendar", at: "field")
      press("grow")
      close("calendar")
      check(window.firstResponder === button, "focus after closing")
      for row in ["A", "B"] {
        press("open-\(row)")
        until("panel") { opened("panel-\(row)") }
        stands(direction, "panel-\(row)", at: "row-\(row)")
        close("panel-\(row)")
      }
      press("flip")
      until("flipped") { host.snapshot?.text(id("side")) != direction }
    }
    func state(_ text: String) { until(text) { host.snapshot?.text(id("state")) == text } }

    press("open-late")
    until("leaving") { opened("leaving") }
    stands("top", "leaving", at: "late")
    press("drop")
    state("dropped")
    stands("top", "leaving", at: "open-late")
    press("restore")
    state("shown")
    stands("top", "leaving", at: "open-late")
    close("leaving")

    press("open-late")
    until("leaving again") { opened("leaving") }
    stands("top", "leaving", at: "late")
    let content = host.views[id("leaving")]!
    let card = content.superview!
    let surface = content.window!
    func place() -> NSPoint { background ? card.frame.origin : surface.frame.origin }
    let last = place()
    press("close")
    check(host.snapshot?.text(id("state")) == "dropped", "box still there")
    until("closed") {
      check(place() == last, "the closing panel moved from \(last) to \(place())")
      return !dialogs.isOpenDialog(id("leaving"))
    }
    press("open-late")
    until("without the box") { opened("leaving") }
    stands("top", "leaving", at: "open-late")
    close("leaving")

    for (open, drop) in [("reveal", "drop"), ("open-late", "both")] {
      press("restore")
      state("shown")
      press(open)
      until(open) { opened("leaving") }
      stands("top", "leaving", at: "late")
      press(drop)
      until("no button after \(open)") { abs(frame("leaving").midX - window.frame.midX) < 2 }
      close("leaving")
    }
    try! frames.write(toFile: "frames.txt", atomically: true, encoding: .utf8)
  }
}
