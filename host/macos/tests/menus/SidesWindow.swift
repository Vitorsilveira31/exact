extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    let window = window!
    let host = sessionView!
    defer { window.orderOut(nil) }
    let background = ProcessInfo.processInfo.arguments.contains("--exact-background")
    func until(_ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        precondition(Date() < deadline)
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    until { host.firstFrameTime != nil && (background || window.isVisible) }
    let dialogs = host.dialogHostStorage as! MacDialogHost
    func id(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    let word = id("word")
    let button = host.views[word]!
    let next = host.views[id("flip")]!
    // The popover is a text between the two buttons.
    func takesNoRoom(_ state: String) {
      guard button.frame.maxY == next.frame.minY else {
        fatalError("\(state) text popover: \(button.frame) then \(next.frame)")
      }
    }
    takesNoRoom("closed")
    dialogs.showDialog(id("aside"), invoker: word, explicit: true)
    until { host.views[id("aside")]?.isHiddenOrHasHiddenAncestor == false }
    takesNoRoom("open")
    dialogs.dismissDialog(id("aside"), notifyClose: true)
    let screen = window.screen!.visibleFrame
    window.center()
    var frames = ""
    func frame(_ view: NSView) -> NSRect {
      view.window!.convertToScreen(view.convert(view.bounds, to: nil))
    }
    func open(_ side: String, _ name: String = "panel", from button: String = "word") {
      let panel = id(name)
      let anchor = host.views[id(button)]!
      let content = host.views[panel]!
      if name == "panel" || name == "pressed" {
        precondition(host.performAccessiblePress(id(button)))
      } else {
        dialogs.showDialog(panel, invoker: word, explicit: true)
      }
      if !background { until { content.window !== window && content.window?.isVisible == true } }
      let p = frame(content)
      let a = frame(anchor)
      let actual =
        p.minX >= a.maxX
        ? "right"
        : p.maxX <= a.minX
          ? "left"
          : p.minY >= a.maxY ? "top" : p.maxY <= a.minY ? "bottom" : "overlap"
      frames += "\(side) -> \(actual) panel \(p) anchor \(a)\n"
      guard actual == side, p.width == 220 else { fatalError(frames) }
      dialogs.dismissDialog(panel, notifyClose: true)
    }
    func vertical(_ side: String) {
      open(side, "vertical")
      let plain = NSView(frame: button.frame)
      button.superview!.addSubview(plain)
      host.views[word] = plain
      open(side, "vertical")
      host.views[word] = button
      plain.removeFromSuperview()
    }
    func flip(_ next: String) {
      precondition(host.performAccessiblePress(id("flip")))
      until { host.snapshot?.text(id("side")) == next }
    }
    func unanchored(_ name: String) -> NSRect {
      let content = host.views[id(name)]!
      dialogs.showDialog(id(name), invoker: nil)
      if !background { until { content.window !== window && content.window?.isVisible == true } }
      defer { dialogs.dismissDialog(id(name), notifyClose: true) }
      return frame(content)
    }
    let plain = unanchored("default")
    let sided = unanchored("panel")
    frames += "unanchored \(plain) and \(sided)\n"
    open("bottom", "default")
    open("right", "pressed", from: "turn")
    open("right")
    vertical("top")
    flip("left")
    open("left")
    vertical("bottom")
    flip("right")
    let language = host.views[id("language")]!
    let logical = host.views[id("logical")]!
    precondition(host.performAccessiblePress(id("language")))
    until { logical.window != nil && frame(logical).minX >= frame(language).maxX }
    precondition(host.performAccessiblePress(id("reverse")))
    until { logical.window != nil && frame(logical).maxX <= frame(language).minX }
    precondition(dialogs.isOpenDialog(id("logical")))
    dialogs.dismissDialog(id("logical"), notifyClose: true)
    flip("right")
    let source = id("source")
    precondition(host.views[source] == nil)
    func sourceX() -> CGFloat {
      let place = host.placement(source, in: host.snapshot!)
      return place.parent.window!.convertToScreen(place.parent.convert(place.frame, to: nil)).midX
    }
    let initial = sourceX()
    let moving = host.views[id("moving")]!
    dialogs.showDialog(id("moving"), invoker: source, explicit: true)
    until { moving.window != nil && abs(frame(moving).midX - initial) < 2 }
    let presenter = moving.window
    precondition(host.performAccessiblePress(id("mirror")))
    until { sourceX() > initial + 200 }
    until { abs(frame(moving).midX - sourceX()) < 2 }
    precondition(moving.window === presenter && dialogs.isOpenDialog(id("moving")))
    dialogs.dismissDialog(id("moving"), notifyClose: true)
    flip("right")
    if background {
      button.frame.origin.x += frame(host).maxX - 20 - frame(button).maxX
    } else {
      window.setFrameOrigin(
        NSPoint(x: window.frame.minX + screen.maxX - 20 - frame(button).maxX, y: window.frame.minY))
    }
    open("left")
    guard plain == sided else { fatalError(frames) }
    try! frames.write(toFile: "frames.txt", atomically: true, encoding: .utf8)
  }
}
