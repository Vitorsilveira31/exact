let fixtureBoardName = "org.example.panel.\(ProcessInfo.processInfo.processIdentifier)"
@MainActor var fixtureAppActive = true

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let host = sessionView, let window, macCoreOffMain == expectsWorker else {
      fatalError("wrong session owner")
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        guard Date() < deadline else { fatalError("waiting for \(label)") }
        RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    func find(_ name: String) -> UInt32 {
      guard let id = host.testIds.first(where: { $0.value == name })?.key else { fatalError(name) }
      return id
    }
    until("accessory launch") { host.firstFrameTime != nil && hasMacStatusItems(host) }
    guard let menus = host.menuHostStorage as? MacMenuHost,
      let status = menus.statusStorage as? MacStatusItems,
      let item = status.items[find("tray")], item.menu == nil, let button = item.button,
      let content = host.views[find("panel")],
      let dialogs = host.dialogHostStorage as? MacDialogHost
    else { fatalError("missing status popover") }
    func openTray() {
      #if canImport(AppKit, _version: 2700)
        if #available(macOS 27, *) {
          guard let delegate = item.expandedInterfaceDelegate else {
            fatalError("missing delegate")
          }
          // A programmatic button click does not start tracking. Drive the delegate,
          // then wait for AppKit to attach its session to the anchored popover.
          delegate.statusItem(item, didBegin: NSStatusItemExpandedInterfaceSession())
          until("expanded session") {
            item.expandedInterfaceSession != nil && dialogs.openDialogIds.contains(find("panel"))
          }
          return
        }
      #endif
      button.performClick(nil)
    }
    // AppKit may park a visible status window one row below the menu bar
    // or at either screen edge before assigning its slot.
    until("status button layout") {
      guard let owner = button.window, owner.isVisible, let screen = owner.screen else {
        return false
      }
      return owner.frame.minX > screen.frame.minX && owner.frame.maxX < screen.frame.maxX
        && owner.frame.maxY == screen.frame.maxY
        && !button.visibleRect.isEmpty
    }
    guard !window.isVisible else { fatalError("unexpected visible primary window") }
    openTray()
    guard fixtureActivationRequested else { fatalError("missing status popover activation") }
    guard dialogs.openDialogIds.contains(find("panel")) else {
      fatalError("popover command failed")
    }
    func anchored(to view: NSView) -> Bool {
      guard let owner = view.window, let panel = content.window, panel !== window,
        panel.isVisible
      else { return false }
      let rect = owner.convertToScreen(view.convert(view.bounds, to: nil))
      let frame = panel.frame
      guard frame.minX <= rect.midX && frame.maxX >= rect.midX else { return false }
      let below = abs(frame.maxY - rect.minY) <= rect.height
      return below || (view !== button && abs(frame.minY - rect.maxY) <= rect.height)
    }
    until("popover on the status button") { anchored(to: button) }
    guard let panel = content.window, !window.isVisible else { fatalError("primary window opened") }
    func sendArrow(_ count: Int) {
      guard let owner = content.window else { fatalError("popover closed") }
      let key = NSEvent.keyEvent(
        with: .keyDown, location: .zero, modifierFlags: [.function, .numericPad],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: owner.windowNumber,
        context: nil, characters: "\u{F701}", charactersIgnoringModifiers: "\u{F701}",
        isARepeat: false, keyCode: 125)!
      owner.sendEvent(key)
      until("popover arrow") { host.snapshot?.text(find("keys")) == String(count) }
    }
    // Nothing in the popover has focus, so its window is the first responder.
    guard panel.makeFirstResponder(nil) else { fatalError("popover kept its responder") }
    sendArrow(1)
    func checkHover() -> (NSView, NSTrackingArea) {
      guard let root = dialogs.nativePopovers.popovers.first?.contentViewController?.view,
        let owner = root.window, owner.acceptsMouseMovedEvents,
        let area = root.trackingAreas.first(where: { $0.options.contains(.mouseMoved) }),
        let receiver = area.owner as? NSResponder
      else { fatalError("popover has no pointer tracking") }
      precondition(host.pointerRoot === host && host.trackingAreas.contains { $0.owner === host })
      func center(_ name: String) -> NSPoint {
        let row = host.views[find(name)]!
        return row.convert(NSPoint(x: row.bounds.midX, y: row.bounds.midY), to: nil)
      }
      func tracking(_ type: NSEvent.EventType, _ point: NSPoint) -> NSEvent {
        NSEvent.enterExitEvent(
          with: type, location: point, modifierFlags: [], timestamp: 0,
          windowNumber: owner.windowNumber, context: nil, eventNumber: 1, trackingNumber: 0,
          userData: nil)!
      }
      func expect(_ name: String) {
        until("hover " + name) { host.snapshot?.text(find("hovered")) == name }
        precondition(host.hoveredNode == find(name) && host.currentCursor == .pointingHand)
      }
      receiver.mouseEntered(with: tracking(.mouseEntered, center("resize")))
      expect("resize")
      receiver.mouseMoved(
        with: NSEvent.mouseEvent(
          with: .mouseMoved, location: center("zoom"), modifierFlags: [], timestamp: 0,
          windowNumber: owner.windowNumber, context: nil, eventNumber: 2, clickCount: 0, pressure: 0
        )!)
      expect("zoom")
      receiver.mouseExited(with: tracking(.mouseExited, .zero))
      until("leave popover") { host.snapshot?.text(find("hovered")) == "" }
      receiver.cursorUpdate(with: tracking(.cursorUpdate, center("resize")))
      expect("resize")
      let key = host.isWindowKey
      host.isWindowKey = false
      guard host.hoveredNode == find("resize") else { fatalError("a key change cleared the hover") }
      host.isWindowKey = key
      // AppKit closes a transient popover when the app resigns. A manual one stays open.
      let popover = dialogs.nativePopovers.popovers.first!
      popover.behavior = .applicationDefined
      NotificationCenter.default.post(
        name: NSApplication.didResignActiveNotification, object: nil)
      popover.behavior = .transient
      until("leave the app") { host.snapshot?.text(find("hovered")) == "" }
      receiver.cursorUpdate(with: tracking(.cursorUpdate, center("resize")))
      expect("resize")
      return (root, area)
    }
    let (root, area) = checkHover()
    let presentations = dialogs.presentedCount
    // Measure AppKit's border and arrow once, independent of the host's theme.
    until("initial window size") { panel.frame.height >= 100 && content.bounds.height == 100 }
    let chromeHeight = panel.frame.height - content.bounds.height
    func matchesHeight(_ height: CGFloat) -> Bool {
      guard let current = content.window else { return false }
      return abs(current.frame.height - chromeHeight - height) <= 1
    }
    func checkSize(_ height: CGFloat) {
      let size = NSSize(width: 240, height: height)
      until("popover size \(size)") {
        host.snapshot?.node(find("panel"))?.frame.size == size && content.bounds.size == size
          && matchesHeight(height) && anchored(to: button)
      }
      guard content.window === panel && panel.isVisible && !window.isVisible else {
        fatalError("resizing replaced or closed the popover")
      }
      guard dialogs.presentedCount == presentations else {
        fatalError("resize presented another popover")
      }
    }
    checkSize(100)
    guard host.performAccessiblePress(find("zoom")) else { fatalError("zoom press refused") }
    until("zoomed document") { host.pageZoom.factor == 1.5 }
    checkSize(100)
    let board = NSPasteboard(name: .init(fixtureBoardName))
    defer { board.releaseGlobally() }
    for height: CGFloat in [180, 100, 180] {
      guard host.performAccessiblePress(find("resize")) else { fatalError("resize press refused") }
      checkSize(height)
      until("copy from status popover") {
        board.string(forType: .string) == (height == 180 ? "Expanded" : "Collapsed")
      }
    }
    guard host.performAccessiblePress(find("close")) else { fatalError("close press refused") }
    until("copy and close from status popover") {
      board.string(forType: .string) == "Closing" && content.window === window && content.isHidden
    }
    until("hover cleared on close") { host.snapshot?.text(find("hovered")) == "" }
    precondition(!root.trackingAreas.contains(area))
    #if canImport(AppKit, _version: 2700)
      if #available(macOS 27, *) {
        until("app cancellation") { item.expandedInterfaceSession == nil }
      }
    #endif
    // The detached view can retain an earlier size. Reopen from the scene.
    content.setFrameSize(NSSize(width: 240, height: 100))
    openTray()
    until("reopened popover") {
      anchored(to: button) && matchesHeight(180)
        && content.bounds.size == NSSize(width: 240, height: 180)
    }
    guard dialogs.presentedCount == presentations + 1 && !window.isVisible else {
      fatalError("reopening changed the primary window or presentation count")
    }
    // A close waiting for Copy belongs only to the opening that received it.
    let beforeReopen = board.changeCount
    guard host.performAccessiblePress(find("close")) else { fatalError("close press refused") }
    dialogs.dismissDialog(find("panel"), notifyClose: true)
    openTray()
    until("copy across reopen") { board.changeCount > beforeReopen && anchored(to: button) }
    guard host.performAccessiblePress(find("resize")) else { fatalError("resize press refused") }
    until("copy in replacement popover") { board.string(forType: .string) == "Collapsed" }
    guard anchored(to: button) else { fatalError("old close dismissed the new popover") }
    guard host.performAccessiblePress(find("dismiss")) else { fatalError("dismiss press refused") }
    until("copy with hidePopover") {
      board.string(forType: .string) == "Dismissed" && content.window === window && content.isHidden
    }
    openTray()
    until("reopened after hidePopover") { anchored(to: button) }
    #if canImport(AppKit, _version: 2700)
      let previous: AnyObject?
      if #available(macOS 27, *) {
        previous = item.expandedInterfaceSession
      } else {
        previous = nil
      }
    #endif
    let beforeCycle = dialogs.presentedCount
    guard host.performAccessiblePress(find("reopen")) else { fatalError("reopen press refused") }
    until("copy and reopen in one action") {
      board.string(forType: .string) == "Reopened" && dialogs.presentedCount == beforeCycle + 1
        && anchored(to: button)
    }
    #if canImport(AppKit, _version: 2700)
      if #available(macOS 27, *) {
        until("replacement session") {
          item.expandedInterfaceSession != nil && item.expandedInterfaceSession !== previous
        }
        // The app replaced its own opening before AppKit delivered the cancellation.
        item.expandedInterfaceDelegate?.statusItemDidEndExpandedInterfaceSession(
          item, animated: false)
        precondition(anchored(to: button))
        status.press(button)
        until("next status toggle") {
          item.expandedInterfaceSession == nil && content.isHidden && !button.isHighlighted
        }
        precondition(dialogs.presentedCount == beforeCycle + 1)
        openTray()
        until("after replacement") { anchored(to: button) }
      }
    #endif
    let version = board.changeCount
    fixtureAppActive = false
    guard host.performAccessiblePress(find("close")) else { fatalError("inactive close refused") }
    until("inactive dismissal") { content.window === window && content.isHidden }
    guard board.changeCount == version else { fatalError("inactive popover copied text") }
    fixtureAppActive = true
    showMacWindow(window)
    until("visible primary window") { window.isVisible }
    fixtureActivationRequested = false
    openTray()
    until("status popover with a visible main window") { anchored(to: button) }
    guard !fixtureActivationRequested else { fatalError("visible app requested activation") }
    dialogs.dismissDialog(find("panel"), notifyClose: true)
    #if canImport(AppKit, _version: 2700)
      if #available(macOS 27, *), let delegate = item.expandedInterfaceDelegate {
        let start = dialogs.presentedCount
        openTray()
        until("tracked opening") { anchored(to: button) }
        item.expandedInterfaceSession?.cancel()
        until("tracking ended") { content.window === window && content.isHidden }
        openTray()
        until("second opening") { anchored(to: button) }
        dialogs.nativePopovers.panel(find("panel"))?.performClose(nil)
        until("platform cancellation") {
          item.expandedInterfaceSession == nil && content.isHidden && !button.isHighlighted
        }
        openTray()
        until("immediate reopen") { anchored(to: button) }
        delegate.statusItemDidEndExpandedInterfaceSession(item, animated: false)
        precondition(anchored(to: button) && dialogs.presentedCount == start + 3)
        let escape = NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
          windowNumber: content.window!.windowNumber, context: nil, characters: "\u{1B}",
          charactersIgnoringModifiers: "\u{1B}", isARepeat: false, keyCode: 53)!
        precondition(host.dispatchMacKeyEvent(escape))
        until("Escape cancellation") {
          item.expandedInterfaceSession == nil && content.isHidden && !button.isHighlighted
        }
      }
    #endif
    #if canImport(AppKit, _version: 2700)
      if #available(macOS 27, *) {
        precondition(host.performAccessiblePress(find("role")))
        until("menu role") { item.menu != nil && item.expandedInterfaceDelegate == nil }
        precondition(host.performAccessiblePress(find("role")))
        until("dialog role") { item.menu == nil && item.expandedInterfaceDelegate != nil }
      }
    #endif
    let ordinary = find("ordinary")
    guard host.performAccessiblePress(ordinary) else { fatalError("ordinary press refused") }
    guard let view = host.views[ordinary] else { fatalError("missing ordinary anchor") }
    func checkPagePopover(_ height: CGFloat) {
      until("page popover \(height) at 150%") {
        anchored(to: view) && content.bounds.size == NSSize(width: 240, height: height)
          && content.convert(content.bounds, to: nil).size
            == NSSize(width: 360, height: height * 1.5)
      }
    }
    checkPagePopover(100)
    sendArrow(2)
    _ = checkHover()
    guard !fixtureActivationRequested else { fatalError("ordinary popover activated the app") }
    guard host.performAccessiblePress(find("resize")) else { fatalError("resize press refused") }
    checkPagePopover(180)
    // The button moved away from the resting pointer.
    until("hover follows the content") { host.snapshot?.text(find("hovered")) != "resize" }
    precondition(host.hoveredNode != find("resize"))
    dialogs.dismissDialog(find("panel"), notifyClose: true)
  }
}
