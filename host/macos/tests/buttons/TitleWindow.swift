extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    window.layoutIfNeeded()
    if window.isKeyWindow { window.resignKey() }
    func node(_ name: String) -> UInt32 {
      guard let id = host.testIds.first(where: { $0.value == name })?.key else {
        fatalError("missing \(name)")
      }
      return id
    }
    func point(_ name: String, x: CGFloat? = nil) -> NSPoint {
      let view = host.views[node(name)]!
      let p = view.convert(NSPoint(x: x ?? view.bounds.midX, y: view.bounds.midY), to: nil)
      precondition(
        (p.y > window.contentLayoutRect.maxY) == (!["below", "good", "play"].contains(name)), name)
      return p
    }
    func click(_ name: String, at p: NSPoint, expecting log: String) {
      guard let hit = host.contentHit(at: p), hit === host.views[node(name)],
        !hit.mouseDownCanMoveWindow
      else { fatalError("window missed \(name) at \(p)") }
      for type in [NSEvent.EventType.leftMouseDown, .leftMouseUp] {
        window.sendEvent(
          NSEvent.mouseEvent(
            with: type, location: p, modifierFlags: [],
            timestamp: ProcessInfo.processInfo.systemUptime,
            windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: 1,
            pressure: type == .leftMouseDown ? 1 : 0)!)
      }
      guard host.snapshot?.text(node("log")) == log else { fatalError("missed press \(log)") }
    }
    // AppKit asks the hit view before delivering the click that activates the window.
    func acceptsFirstClick(_ name: String) -> Bool {
      let hit = host.contentHit(at: point(name))
      return hit?.acceptsFirstMouse(for: nil) == true
    }
    precondition(acceptsFirstClick("play"))
    precondition(!acceptsFirstClick("good"))
    guard !window.isKeyWindow else { fatalError("already key") }
    click("good", at: point("good"), expecting: "-")
    let grades = host.snapshot?.text(node("grades"))
    guard grades == "Grades: 0" else { fatalError("activation gave \(String(describing: grades))") }
    // Direct sendEvent checks first-mouse acceptance but lacks the window server's activation.
    if !window.isKeyWindow { window.becomeKey() }
    click("good", at: point("good"), expecting: "-")
    precondition(host.snapshot?.text(node("grades")) == "Grades: 1")
    window.resignKey()
    precondition(!window.isKeyWindow)
    click("play", at: point("play"), expecting: "-L")
    if !host.testIds.values.contains("box") { return }
    for name in ["below", "box", "caption", "swatch", "painted"] {
      precondition(acceptsFirstClick(name), name)
    }
    for name in ["inner", "ground"] { precondition(!acceptsFirstClick(name), name) }
    for name in ["swatch", "inner"] {
      precondition(host.contentHit(at: point(name)) === host.views[node(name)], name)
    }
    // The space beside a switch belongs to the row around it.
    let form = host.views[node("switch")]!
    for (x, taker) in [(4, form), (form.bounds.midX, form.subviews[0])] {
      let hit = host.contentHit(at: point("switch", x: x))
      precondition(hit === taker && hit!.acceptsFirstMouse(for: nil), "switch at \(x)")
    }
    let preview = host.views[node("preview")] as! NSScrollView
    // The clip view takes the hit beside a document that is smaller than its port.
    for part in [preview.documentView!, preview.contentView] {
      precondition(part.acceptsFirstMouse(for: nil), "\(part)")
    }
    precondition(host.contentHit(at: point("preview")) === preview.documentView!)
    click("box", at: point("box", x: 8), expecting: "-LB")
    click("box", at: point("caption"), expecting: "-LBB")
    click("painted", at: point("painted"), expecting: "-LBBP")
    precondition((host.views[node("painted")] as? SceneBoxView)?.isDisabled == true)
    precondition(!acceptsFirstClick("painted"))
    click("painted", at: point("painted"), expecting: "-LBBP")
    precondition(host.contentHit(at: point("ground"))?.mouseDownCanMoveWindow == true)
    click("below", at: point("below"), expecting: "-LBBPL")
    click("painted", at: point("painted"), expecting: "-LBBPLP")
    func checkClose() {
      let close = window.standardWindowButton(.closeButton)!
      let center = close.convert(NSPoint(x: close.bounds.midX, y: close.bounds.midY), to: nil)
      precondition(host.superview?.hitTest(center) === close)
      precondition(host.contentHit(at: center) == nil)
    }
    checkClose()
    // A visible title covers the content below it.
    window.titleVisibility = .hidden
    window.toolbarStyle = .unified
    window.toolbar = NSToolbar(identifier: "content")
    window.layoutIfNeeded()
    precondition(window.toolbar?.isVisible == true)
    click("box", at: point("caption"), expecting: "-LBBPLPB")
    click("painted", at: point("painted"), expecting: "-LBBPLPBP")
    checkClose()
    window.titlebarAppearsTransparent = false
    precondition(host.contentHit(at: point("box")) == nil)
    window.titlebarAppearsTransparent = true
    window.toolbar?.insertItem(withItemIdentifier: .space, at: 0)
    precondition(window.toolbar?.items.count == 1)
    precondition(host.contentHit(at: point("box")) == nil)
  }
}
