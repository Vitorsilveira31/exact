class PageApplication: NSApplication {
  var hiddenForTest = false
  override var isHidden: Bool { hiddenForTest }
}

class PageWindow: NSWindow {
  var covered = true
  var minimized = false
  var main = false
  override var isMainWindow: Bool { main }
  override var isVisible: Bool { !minimized }
  override var isMiniaturized: Bool { minimized }
  override var occlusionState: NSWindow.OcclusionState { covered ? [] : [.visible] }
}

private final class SelectionPanel: NSPanel {
  var key = false
  override var isKeyWindow: Bool { key }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, let appHandle,
      let windows = windowRegistryStorage as? MacWindowRegistry, macCoreOffMain == expectsWorker
    else { fatalError("missing app or wrong window owner") }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while true {
        window.layoutIfNeeded()
        if ready() { return }
        if Date() > deadline {
          fatalError(
            "waiting for \(label), \(windows.liveCount) windows, \(host.testIds.values.sorted())")
        }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func find(_ name: String, in view: SessionView) -> UInt32? {
      view.testIds.first { $0.value == name }?.key
    }
    func label(_ name: String, in view: SessionView) -> String? {
      find(name, in: view).flatMap { view.snapshot?.text($0) }
    }
    func press(_ name: String, in view: SessionView) {
      guard let node = find(name, in: view), view.performAccessiblePress(node) else {
        fatalError("press \(name) refused")
      }
    }
    func message(_ id: UInt64) -> SessionView {
      let secondary = { windows.findWindow(sessionId: id, targetId: nil) }
      until("message \(id)") {
        guard let win = secondary(), let view = win.sessionView else { return false }
        win.layoutIfNeeded()
        return label("title", in: view) == "Message"
      }
      return secondary()!.sessionView!
    }

    until("inbox") { find("open-0", in: host) != nil }
    guard let bar = window.toolbar, bar.allowsUserCustomization, bar.autosavesConfiguration else {
      fatalError("missing customizable window toolbar")
    }
    let archive = NSToolbarItem.Identifier("exact.command.archive")
    let refresh = NSToolbarItem.Identifier("exact.command.refresh")
    func checkLayout(_ window: NSWindow, edited: Bool = true) {
      window.layoutIfNeeded()
      let toolbar = window.accessibilityChildren()?.compactMap { $0 as? NSAccessibilityProtocol }
        .first { $0.accessibilityRole() == .toolbar }
      let names = toolbar?.accessibilityChildren()?.compactMap {
        ($0 as? NSAccessibilityProtocol)?.accessibilityLabel()
      }
      guard let bar = window.toolbar, bar.displayMode == (edited ? .iconAndLabel : .iconOnly),
        bar.items.filter({ $0.itemIdentifier.rawValue.hasPrefix("exact.command.") }).map(\.label)
          == (edited ? ["Refresh", "Archive"] : ["Archive", "Refresh"]),
        let item = bar.items.first(where: { $0.itemIdentifier == archive }),
        item.paletteLabel == "Archive", item.image?.accessibilityDescription == "Archive",
        item.menuFormRepresentation?.title == "Archive", names?.contains("Archive") == true
      else {
        fatalError("lost window commands or display mode \(window.toolbar!.items.map(\.label))")
      }
    }
    if CommandLine.arguments.contains("--restored") {
      checkLayout(window)
      return
    }
    guard bar.items.map(\.label) == ["Archive", "Share", "Refresh"] else {
      fatalError("unexpected default items \(bar.items.map(\.label))")
    }
    bar.displayMode = .iconOnly
    guard let item = bar.items.first(where: { $0.itemIdentifier == refresh }),
      let button = item.view as? NSButton, button.title == "Refresh",
      item.menuFormRepresentation?.title == "Refresh", item.paletteLabel == "Refresh"
    else { fatalError("missing text button in icon mode") }
    let rows = find("rows", in: host)!
    guard let list = host.views[rows] as? SceneScrollView, scriptAppScroll(host, rows, 1200),
      scriptAppScrollSettle(host, rows)
    else { fatalError("scroll refused") }
    until("message row") { find("open-30", in: host) != nil }
    press("open-30", in: host)
    let detail = message(2)
    func checkInk(_ view: NSView, _ ink: NSColor, _ name: String) {
      view.displayIfNeeded()
      let layer = view.layer!
      let bitmap = macBitmapContext(Int(layer.bounds.width * 2), Int(layer.bounds.height * 2), 2)!
      layer.render(in: bitmap)
      let image = NSBitmapImageRep(cgImage: bitmap.makeImage()!)
      let expected = ink.usingColorSpace(.sRGB)!
      for y in 0..<image.pixelsHigh {
        for x in 0..<image.pixelsWide {
          guard let pixel = image.colorAt(x: x, y: y)?.usingColorSpace(.sRGB),
            pixel.alphaComponent > 0.8
          else { continue }
          if abs(pixel.redComponent - expected.redComponent) < 0.08,
            abs(pixel.greenComponent - expected.greenComponent) < 0.08,
            abs(pixel.blueComponent - expected.blueComponent) < 0.08
          {
            return
          }
        }
      }
      preconditionFailure("no \(name) pixels in \(expected)")
    }
    func checkSelection(_ view: SessionView, active: Bool) {
      func item(_ name: String) -> NSView { view.views[find(name, in: view)!]! }
      let fill =
        active
        ? NSColor.selectedContentBackgroundColor : .unemphasizedSelectedContentBackgroundColor
      let ink = active ? NSColor.alternateSelectedControlTextColor : .unemphasizedSelectedTextColor
      view.effectiveAppearance.performAsCurrentDrawingAppearance {
        for name in ["selected", "fill", "fill-link", "caption-fill"] {
          let surface = (item(name) as? SceneLinkTextView)?.textView ?? item(name)
          surface.displayIfNeeded()
          precondition(
            surface.layer?.backgroundColor == fill.cgColor, "selection fill \(name) \(active)")
        }
        checkInk(item("selected-text"), ink, "text")
        checkInk(item("icon"), ink, "icon")
        let face = (item("native") as! SceneControlView).face!
        checkInk(face, ink, "button title")
      }
    }
    host.isWindowKey = true
    detail.isWindowKey = false
    checkSelection(host, active: true)
    checkSelection(detail, active: false)
    host.isWindowKey = false
    detail.isWindowKey = true
    checkSelection(host, active: false)
    checkSelection(detail, active: true)
    let search = NSSearchField(frame: NSRect(x: 0, y: 0, width: 120, height: 24))
    detail.addSubview(search)
    precondition(detail.window!.makeFirstResponder(search))
    checkSelection(detail, active: true)
    let previous = detail.window?.appearance
    detail.window?.appearance = NSAppearance(named: macViewIsDark(detail) ? .aqua : .darkAqua)
    checkSelection(detail, active: true)
    checkSelection(host, active: false)
    detail.window?.appearance = previous
    detail.window?.makeFirstResponder(detail)
    search.removeFromSuperview()
    detail.isWindowKey = false
    let panel = SelectionPanel(
      contentRect: host.bounds, styleMask: .titled, backing: .buffered, defer: false)
    let selected = host.views[find("selected", in: host)!]!
    let parent = selected.superview!
    panel.contentView!.addSubview(selected)
    for key in [false, true, false] {
      panel.key = key
      NotificationCenter.default.post(
        name: key ? NSWindow.didBecomeKeyNotification : NSWindow.didResignKeyNotification,
        object: panel)
      selected.displayIfNeeded()
      panel.effectiveAppearance.performAsCurrentDrawingAppearance {
        let fill =
          key ? NSColor.selectedContentBackgroundColor : .unemphasizedSelectedContentBackgroundColor
        precondition(selected.layer?.backgroundColor == fill.cgColor, "panel selection \(key)")
      }
    }
    parent.addSubview(selected)
    let target = "exact:entity:note:/note"
    guard findAppWindowByTarget(appHandle, target) == 2 else { fatalError("unregistered note") }
    checkLayout(detail.window!, edited: false)
    press("star", in: detail)
    until("local edit") { label("title", in: detail) == "Starred" }
    let share = NSToolbarItem.Identifier("exact.command.share")
    guard detail.window!.toolbar!.items.map(\.itemIdentifier) == [archive, share, refresh]
    else { fatalError("Share did not appear in its declared position") }
    let inboxSize = host.frame.size
    press("again", in: host)
    until("reuse request") { label("requests", in: host) == "Reuse 1" }
    guard windows.liveCount == 2, label("title", in: detail) == "Starred" else {
      fatalError("reopening the same destination lost its state")
    }
    guard host.frame.size == inboxSize, abs(host.bounds.width * 1.25 - inboxSize.width) < 0.01,
      abs(host.bounds.height * 1.25 - inboxSize.height) < 0.01,
      detail.bounds.size == detail.frame.size
    else { fatalError("page zoom must follow the issuing window across reuse") }
    press("fresh", in: host)
    let copy = message(3)
    guard copy.frame.size == inboxSize, copy.bounds.size == inboxSize else {
      fatalError("new window inherited the inbox zoom")
    }
    guard windows.liveCount == 3, copy !== detail, label("title", in: detail) == "Starred",
      host.views[rows] === list, abs(list.mainAxis().offset - 1200) < 1
    else { fatalError("fresh window changed another window") }
    func page(_ state: String) {
      until("inbox page \(state)") { label("page", in: host) == state }
      guard label("page", in: detail) == "visible live 0 idle" else {
        fatalError("restoring the inbox changed another page")
      }
    }
    page("visible live 0 idle")
    let center = NotificationCenter.default
    let occlusion = NSWindow.didChangeOcclusionStateNotification
    // A newly ordered window can report no visible pixels until its first presentation.
    host.isWindowKey = true
    page("visible live 0 key")
    // An alert takes the keyboard from its window. Only another window or app takes the focus.
    window.main = true
    host.isWindowKey = false
    guard host.windowPage.sample(host).focused else { fatalError("an alert took the focus") }
    page("visible live 0 key")
    window.main = false
    center.post(name: NSWindow.didResignMainNotification, object: window)
    page("visible live 0 idle")
    window.main = true
    center.post(name: NSWindow.didBecomeMainNotification, object: window)
    page("visible live 0 key")
    host.isWindowKey = true
    window.main = false
    window.covered = false
    center.post(name: occlusion, object: window)
    window.covered = true
    center.post(name: occlusion, object: window)
    page("hidden live 0 idle")
    window.covered = false
    center.post(name: occlusion, object: window)
    page("visible live 0 key")
    // Neither Space shows a window while it enters or leaves full screen.
    for (starts, ends) in [
      (NSWindow.willEnterFullScreenNotification, NSWindow.didEnterFullScreenNotification),
      (NSWindow.willExitFullScreenNotification, NSWindow.didExitFullScreenNotification),
    ] {
      center.post(name: starts, object: window)
      window.covered = true
      center.post(name: occlusion, object: window)
      host.isWindowKey = false
      page("visible live 0 idle")
      window.covered = false
      center.post(name: ends, object: window)
      window.covered = true
      center.post(name: occlusion, object: window)
      page("hidden live 0 idle")
      window.covered = false
      host.isWindowKey = true
      center.post(name: occlusion, object: window)
      page("visible live 0 key")
    }
    window.minimized = true
    center.post(name: NSWindow.didMiniaturizeNotification, object: window)
    page("hidden live 0 idle")
    host.isWindowKey = false
    window.minimized = false
    center.post(name: NSWindow.didDeminiaturizeNotification, object: window)
    page("visible live 0 idle")
    let app = NSApp as! PageApplication
    app.hiddenForTest = true
    center.post(name: NSApplication.didHideNotification, object: app)
    until("both windows hidden") {
      [host, detail].allSatisfy { label("page", in: $0) == "hidden live 0 idle" }
    }
    app.hiddenForTest = false
    center.post(name: NSApplication.didUnhideNotification, object: app)
    until("both windows visible") {
      [host, detail].allSatisfy { label("page", in: $0) == "visible live 0 idle" }
    }
    let original = host.session
    press("hide", in: host)
    until("command-only hide") { keptWindow.active && window.alphaValue == 0.375 }
    page("hidden kept 0 idle")
    guard host.bounds.size == inboxSize else { fatalError("reset left the inbox scaled") }
    guard !host.retired, host.session == original, detail.window?.alphaValue == 1,
      copy.window?.alphaValue == 1, windows.liveCount == 3
    else { fatalError("hide changed another window or lost a session") }
    // AppKit has not presented the window yet when it becomes key.
    window.covered = true
    press("show", in: host)
    until("window focus after revision") {
      !keptWindow.active && window.alphaValue == 1 && label("requests", in: host) == "Reuse 2"
    }
    page("visible live 1 idle")
    window.covered = false
    center.post(name: occlusion, object: window)
    guard NSApp.delegate?.applicationShouldHandleReopen?(NSApp, hasVisibleWindows: true) == true,
      host.views[rows] === list, abs(list.mainAxis().offset - 1200) < 1
    else { fatalError("window focus left a stale reopen or lost the scrolled inbox") }
    press("chain", in: host)
    until("ordered commands") { window.alphaValue == 0.75 }
    guard !keptWindow.active else { fatalError("hide overtook focus") }
    page("visible live 2 idle")
    window.performClose(nil)
    page("hidden kept 2 idle")
    guard !applicationShouldTerminateAfterLastWindowClosed(NSApp), windows.liveCount == 3,
      !host.retired, host.session == original
    else { fatalError("Close retired the inbox") }
    copy.window?.performClose(nil)
    until("retired copy") { windows.liveCount == 2 && copy.session == nil }
    guard NSApp.delegate?.applicationShouldHandleReopen?(NSApp, hasVisibleWindows: true) == false,
      host.views[rows] === list, abs(list.mainAxis().offset - 1200) < 1,
      label("title", in: detail) == "Starred", host.session == original
    else { fatalError("Dock reopen lost the scrolled inbox or its sibling") }
    page("visible live 3 idle")
    // The next page hides Share itself. Moving another command past it must
    // leave its place in the inbox alone.
    press("leave", in: detail)
    until("new destination") {
      label("other", in: detail) == "Other" && findAppWindowByTarget(appHandle, target) == 0
    }
    guard windows.findWindow(sessionId: 0, targetId: target) == nil else {
      fatalError("reusing a window that left the destination")
    }
    let owner = MacToolbarHost.of(detail)
    let active = detail.window!.toolbar!
    let done = find("done", in: detail)!
    let doneID = NSToolbarItem.Identifier("exact.chrome.\(done)")
    guard let pageSearch = active.items.last as? NSSearchToolbarItem,
      active.items.first?.itemIdentifier == MacToolbarHost.backId,
      !active.items.contains(where: { $0.itemIdentifier == share }),
      owner.toolbarAllowedItemIdentifiers(active) == [archive, refresh],
      owner.toolbarImmovableItemIdentifiers(active) == [
        MacToolbarHost.backId, doneID, pageSearch.itemIdentifier,
      ],
      let index = active.items.firstIndex(where: { $0.itemIdentifier == archive })
    else { fatalError("missing page controls \(active.items.map(\.itemIdentifier))") }
    // A page replaces its action with a default while AppKit is still finishing the move.
    let priorItems = owner.items.filter { $0.nodeId != done }
    let pageAction = MacToolbarHost.ItemSpec(
      identifier: "exact.chrome.test", title: "Done", toolTip: nil, symbolName: nil,
      nodeId: 0, enabled: true, leading: false)
    owner.sync(items: priorItems + [pageAction], showBack: true, search: pageSearch)
    owner.projectPage(detail.window!)
    precondition(active.items.contains { $0.itemIdentifier.rawValue == pageAction.identifier })
    active.removeItem(at: index)
    active.insertItem(withItemIdentifier: archive, at: index + 1)
    active.displayMode = .iconAndLabel
    refreshDialogToolbar(detail)
    until("customization in inbox") {
      bar.items.map(\.itemIdentifier) == [refresh, share, archive]
        && bar.displayMode == .iconAndLabel
    }
    guard active.items.last === pageSearch,
      active.items.map(\.itemIdentifier) == [
        MacToolbarHost.backId, refresh, archive, doneID, pageSearch.itemIdentifier,
      ]
    else { fatalError("lost a page update during customization") }
    guard
      let doneButton = active.items.first(where: { $0.itemIdentifier == doneID })?.view
        as? NSButton,
      detail.window!.defaultButtonCell === doneButton.cell
    else { fatalError("Return lost the new page default during the move") }
    bar.removeItem(at: 1)
    checkLayout(detail.window!)
    checkLayout(window)
    guard let command = active.items.first(where: { $0.itemIdentifier == archive }) else {
      fatalError("missing Archive")
    }
    press("second", in: detail)
    until("renamed Archive") { command.label == "Archive 2" }
    guard active.items.first(where: { $0.itemIdentifier == archive }) === command,
      active.items.map(\.itemIdentifier) == [
        MacToolbarHost.backId, refresh, archive, doneID, pageSearch.itemIdentifier,
      ],
      command.paletteLabel == "Archive 2", command.menuFormRepresentation?.title == "Archive 2",
      command.target === owner
    else { fatalError("renaming Archive changed its position, label or target") }
    func archiveMessage(_ item: NSToolbarItem) {
      guard let action = item.action, item.isEnabled,
        NSApp.sendAction(action, to: item.target, from: item)
      else { fatalError("Archive unavailable after leaving the message") }
    }
    press("again", in: host)
    let replacement = message(4)
    checkLayout(replacement.window!)
    precondition(detail.performNavigationBack())
    until("back to the message") { active.items.map(\.itemIdentifier) == [refresh, archive] }
    precondition(active.items.last === command && command.label == "Archive 2")
    archiveMessage(command)
    until("archive message 2") { label("folders", in: detail) == "inbox archived" }
    for toolbar in [active, owner.savedToolbar] {
      guard toolbar.items.first(where: { $0.itemIdentifier == refresh })?.isEnabled == false
      else { fatalError("stale command state in \(toolbar.identifier)") }
    }
    precondition(label("folders", in: host) == "inbox inbox" && button.isEnabled)
    archiveMessage(bar.items.first { $0.itemIdentifier == archive }!)
    until("archive message 1") { label("folders", in: host) == "archived inbox" }
    precondition(label("folders", in: detail) == "inbox archived")
    guard label("window-name", in: host) == "Window main.",
      label("window-name", in: replacement) == "Window ."
    else { fatalError("wrong primary or unnamed window identity") }
    press("compose", in: host)
    let compose = message(5)
    precondition(label("window-name", in: compose) == "Window compose.")
    press("compose-away", in: host)
    until("retarget same named window") {
      windows.liveCount == 4 && label("other", in: compose) == "Other"
        && label("window-name", in: compose) == "Window compose."
    }
    let before = exact_app_auth_epoch(appHandle)
    press("sign-out", in: host)
    until("sibling sign-out") {
      label("login", in: host) == "Signed out" && windows.liveCount == 1
        && detail.session == nil && replacement.session == nil && compose.session == nil
    }
    guard
      window.toolbar?.items.contains(where: {
        $0.itemIdentifier.rawValue.hasPrefix("exact.command.")
      }) != true,
      bar.items.map(\.itemIdentifier) == [refresh, archive]
    else { fatalError("hiding the command row left commands visible or erased the arrangement") }
    guard findAppWindowByTarget(appHandle, target) == 0 else { fatalError("stale target") }
    let late = windows.openAuxiliaryWindow(
      planData: planData, url: "/note", title: "Late", size: host.bounds.size, targetId: target,
      reuse: false, epoch: before)
    until("sign-out during launch") { windows.liveCount == 1 && late.sessionView?.session == nil }
    guard late.sessionView?.snapshot == nil else { fatalError("stale launch displayed a message") }
    print(
      "Checked list windows, reuse after navigation, independent edits, scroll, close and sign-out")

  }
}
