extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let first = window, let host = sessionView,
      let windows = windowRegistryStorage as? MacWindowRegistry, macCoreOffMain == expectsWorker
    else { fatalError("missing window") }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError("waiting for \(label)") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func find(_ name: String, in host: SessionView) -> UInt32? {
      host.testIds.first { $0.value == name }?.key
    }
    func item(_ name: String, in window: NSWindow, of host: SessionView) -> NSToolbarItem? {
      window.layoutIfNeeded()
      guard let node = find(name, in: host) else { return nil }
      return window.toolbar?.items.first { $0.tag == Int(node) }
    }
    func picked(_ host: SessionView, _ label: String) -> NSSharingServicePicker {
      until("picker \(label)") { host.sharing.picker != nil }
      let picker = host.sharing.picker!
      host.sharing.sharingServicePicker(picker, didChoose: nil)
      return picker
    }
    /// AppKit can finish tracking inside mouseDown or on the next window event.
    func click(_ view: NSView, in window: NSWindow) {
      let point = view.convert(NSPoint(x: view.bounds.midX, y: view.bounds.midY), to: nil)
      func event(_ type: NSEvent.EventType) -> NSEvent {
        NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseDown ? 1 : 0)!
      }
      NSApp.postEvent(event(.leftMouseUp), atStart: true)
      window.sendEvent(event(.leftMouseDown))
      if let up = window.nextEvent(
        matching: .leftMouseUp, until: .distantPast, inMode: .eventTracking, dequeue: true)
      {
        window.sendEvent(up)
      }
    }
    func check(_ name: String, in window: NSWindow, of host: SessionView) {
      until("\(name) in the toolbar") { item(name, in: window, of: host)?.isVisible == true }
      let button = item(name, in: window, of: host)!.view!
      precondition(button.window === window && button.toolTip == button.accessibilityLabel())
      click(button, in: window)
      let picker = picked(host, name)
      guard picker.source === button, picker.rect == button.bounds, !picker.rect.isEmpty else {
        fatalError("\(name) opened at \(picker.rect) of \(String(describing: picker.source))")
      }
    }
    until("reader") { find("icon-reader", in: host) != nil }
    check("words-reader", in: first, of: host)
    check("icon-reader", in: first, of: host)

    precondition(host.performAccessiblePress(find("again-reader", in: host)!))
    until("second window") {
      windows.findWindow(sessionId: 2, targetId: nil)?.sessionView.map {
        find("icon-reader", in: $0) != nil
      } == true
    }
    let second = windows.findWindow(sessionId: 2, targetId: nil)!
    check("icon-reader", in: second, of: second.sessionView!)
    check("words-reader", in: first, of: host)

    precondition(host.performAccessiblePress(find("open-reader", in: host)!))
    until("sheet") { macInputWindow(host) !== first && find("icon-notes", in: host) != nil }
    check("icon-notes", in: macInputWindow(host)!, of: host)

    let other = second.sessionView!
    second.contentMinSize = NSSize(width: 10, height: 10)
    second.setContentSize(NSSize(width: 150, height: 300))
    until("overflow") { item("icon-reader", in: second, of: other)?.isVisible == false }
    precondition(other.performAccessiblePress(find("icon-reader", in: other)!))
    let picker = picked(other, "overflow")
    let content = second.contentView!
    let edge = content.convert(picker.rect, to: nil)
    let page = second.contentLayoutRect
    guard picker.source === content,
      edge == NSRect(x: page.maxX - 1, y: page.maxY - 1, width: 1, height: 1)
    else { fatalError("overflow opened at \(edge) of \(page)") }
  }
}
