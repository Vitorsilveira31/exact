@MainActor func exerciseAutomatic(_ app: ExactMacAppDelegate, _ window: ExactWindow) {
  guard let registry = app.windowRegistryStorage as? MacWindowRegistry else {
    fatalError("missing registry")
  }
  func until(_ ready: () -> Bool) {
    let deadline = Date().addingTimeInterval(10)
    while !ready() {
      guard Date() < deadline else { fatalError("window policy transition") }
      RunLoop.main.run(mode: .default, before: deadline)
    }
  }
  window.miniaturize(nil)
  until { window.isMiniaturized }
  precondition(NSApp.activationPolicy() == .regular)
  window.deminiaturize(nil)
  until { !window.isMiniaturized }
  let settings = registry.openAuxiliaryWindow(
    planData: app.planData, url: "/settings", title: "Settings",
    size: NSSize(width: 400, height: 300),
    targetId: "exact:window:settings", reuse: false, epoch: exact_app_auth_epoch(app.appHandle))
  window.performClose(nil)
  precondition(NSApp.activationPolicy() == .regular && settings.isVisible)
  let panel = NSPanel(
    contentRect: NSRect(x: 0, y: 0, width: 100, height: 100),
    styleMask: [.nonactivatingPanel], backing: .buffered, defer: false)
  panel.orderFront(nil)
  settings.close()
  until { NSApp.activationPolicy() == .accessory }
  precondition(panel.isVisible && !window.isVisible && NSApp.keyWindow !== panel)
  panel.orderOut(nil)

  func open(_ target: String, tab: ExactWindow? = nil) -> ExactWindow {
    registry.openAuxiliaryWindow(
      planData: app.planData, url: target == "settings" ? "/settings" : "/", title: target,
      size: NSSize(width: 400, height: 300), targetId: "exact:window:" + target,
      reuse: true, epoch: exact_app_auth_epoch(app.appHandle),
      placement: tab == nil ? .automatic : .tab, source: tab)
  }
  let again = open("settings")
  again.orderOut(nil)
  app.updateMacActivation()
  precondition(NSApp.activationPolicy() == .accessory)
  precondition(open("settings") === again && NSApp.activationPolicy() == .regular)
  again.close()
  until { NSApp.activationPolicy() == .accessory }

  let document = NSDocument()
  let page = NSWindow(
    contentRect: window.frame, styleMask: [.titled, .closable],
    backing: .buffered, defer: false)
  page.isReleasedWhenClosed = false
  document.addWindowController(NSWindowController(window: page))
  showMacDocument(document)
  precondition(page.isVisible && NSApp.activationPolicy() == .regular)
  document.close()
  until { NSApp.activationPolicy() == .accessory }

  let first = open("first")
  let second = open("second", tab: first)
  precondition(first.tabbedWindows?.count == 2 && NSApp.activationPolicy() == .regular)
  second.close()
  until { first.isVisible }
  precondition(NSApp.activationPolicy() == .regular)
  first.close()
  until { NSApp.activationPolicy() == .accessory }

  precondition(open("main") === window)
  precondition(!app.keptWindow.active && window.isVisible && NSApp.activationPolicy() == .regular)
  window.performClose(nil)
  until { NSApp.activationPolicy() == .accessory }
}
