extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong owner")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView? { find(name).flatMap { host.views[$0] } }
    func until(_ name: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(5)
      while !ready() {
        if Date() > deadline { fatalError("waiting for \(name)") }
        RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    func press(_ name: String) {
      until(name) { view(name)?.window != nil }
      precondition(host.performAccessiblePress(find(name)!))
    }
    func panel(_ name: String) -> NSView {
      until(name) { view(name)?.window != nil }
      return view(name)!.superview!.superview!
    }
    func dismiss(_ scrim: NSView) {
      let target = scrim.hitTest(NSPoint(x: 8, y: 8))!
      precondition(
        !target.isAccessibilityElement() && (target.accessibilityChildren() ?? []).isEmpty)
      target.mouseDown(
        with: NSEvent.mouseEvent(
          with: .leftMouseDown, location: .zero, modifierFlags: [],
          timestamp: 0, windowNumber: window.windowNumber, context: nil, eventNumber: 1,
          clickCount: 1, pressure: 1)!)
      until("outside click") { scrim.window == nil }
    }
    press("open")
    let scrim = panel("editor")
    func check(_ expected: Int) {
      window.layoutIfNeeded()
      let surface = scrim.superview!
      let rect = CGRect(x: surface.bounds.maxX - 16, y: 16, width: 2, height: 2)
      let pixels = surface.bitmapImageRepForCachingDisplay(in: rect)!
      surface.cacheDisplay(in: rect, to: pixels)
      let color = pixels.colorAt(x: 0, y: 0)!
      for value in [color.redComponent, color.greenComponent, color.blueComponent] {
        if abs(value * 255 - CGFloat(expected)) > 1 || color.alphaComponent != 1 {
          fatalError("expected \(expected) over white, got \(color) in \(pixels.colorSpace)")
        }
      }
    }
    check(153)
    press("change")
    until("dark backdrop") { macViewIsDark(scrim.subviews.first!) }
    check(102)
    guard macViewIsDark(view("editor")!) else { fatalError("dark backdrop over a light editor") }
    press("change")
    until("light backdrop") { !macViewIsDark(scrim.subviews.first!) }
    check(153)
    precondition(!macViewIsDark(view("editor")!))
    dismiss(scrim)
    press("blur")
    let preview = panel("preview")
    let material = preview.subviews.first!.subviews.first as! NSVisualEffectView
    precondition(material.material == .popover && material.blendingMode == .withinWindow)
    let workspace = NSWorkspace.shared
    precondition(material.isHidden == workspace.accessibilityDisplayShouldReduceTransparency)
    material.isHidden.toggle()
    workspace.notificationCenter.post(
      name: NSWorkspace.accessibilityDisplayOptionsDidChangeNotification, object: nil)
    guard material.isHidden == workspace.accessibilityDisplayShouldReduceTransparency else {
      fatalError("display options changed but the material did not refresh")
    }
    precondition(macViewIsDark(preview.subviews.first!))
    let backdrop = preview.subviews.first!
    dismiss(preview)
    guard backdrop.window == nil else { fatalError("the backdrop outlived its dialog") }
    material.isHidden.toggle()
    let left = material.isHidden
    workspace.notificationCenter.post(
      name: NSWorkspace.accessibilityDisplayOptionsDidChangeNotification, object: nil)
    guard material.isHidden == left else { fatalError("a closed dialog still observes") }
  }
}
