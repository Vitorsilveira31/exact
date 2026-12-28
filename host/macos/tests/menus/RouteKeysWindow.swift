extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    let keys = DialogKeys(host)
    keys.useWindows()
    func resize(_ width: CGFloat) {
      window.setContentSize(NSSize(width: width, height: 700))
      window.layoutIfNeeded()
    }
    func sheet(_ name: String) -> NSWindow {
      let id = keys.node(name)
      keys.wait("sheet \(name)") {
        host.routeSheets.front != nil && !host.routeSheets.transitioning
          && host.views[id]?.window === host.routeSheets.front
      }
      return host.routeSheets.front!
    }
    func back() {
      precondition(host.performNavigationBack())
      keys.wait("page without a sheet") {
        host.routeSheets.front == nil && !host.routeSheets.transitioning
      }
    }

    resize(1100)
    window.becomeKey()
    keys.press("open-detail")
    _ = keys.node("detail")
    keys.expect("the page", "p")

    keys.press("open-info")
    let info = keys.node("info")
    keys.wait("inspector beside the page") { host.views[info]?.window === window }
    keys.expect("the inspector", "i", key: "i")
    keys.expect("the page beside it", "p")
    window.resignKey()
    resize(500)
    _ = sheet("info")
    keys.expect("the inspector as a sheet", "i", key: "i")
    keys.expect("the page behind it", "", key: "j")
    back()

    keys.press("open-form")
    let form = sheet("form")
    keys.expect("the sheet", "s")
    keys.expect("the page behind the sheet", "", key: "j")
    keys.open("tip")
    keys.expect("the popover in the sheet", "t") { keys.open("tip") }
    keys.open("tip")
    keys.expect("the sheet behind the popover", "u", key: "u", in: form)
    keys.expect("the popover before the sheet", "t", in: form) { keys.open("tip") }
    keys.close("tip")
    keys.open("ask")
    keys.expect("the dialog over the sheet", "d")
    keys.expect("the sheet behind the dialog", "", key: "u", in: form)
    keys.close("ask")
    keys.expect("the sheet again", "s")
    back()
    window.becomeKey()
    keys.expect("the page again", "p")
    keys.finish()
  }
}
