extension ExactMacAppDelegate {
  /// A page without an outlet: its entry does not name its node, and nothing but the header's
  /// buttons asks for a toolbar.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing app") }
    func until(_ label: @autoclosure () -> String, _ met: () -> Bool) {
      let limit = Date().addingTimeInterval(8)
      while !met() {
        if Date() > limit { fatalError(label()) }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
      }
    }
    func shown(_ text: String) -> Bool {
      guard let scene = host.snapshot else { return false }
      return scene.order.contains { scene.text($0) == text }
    }
    func item(_ name: String, in window: NSWindow?) -> NSToolbarItem? {
      window?.toolbar?.items.first { $0.label == name && $0.isEnabled }
    }
    func press(_ name: String, in window: NSWindow?) {
      until("no \(name) in the toolbar") { item(name, in: window) != nil }
      let button = item(name, in: window)!
      guard let action = button.action, NSApp.sendAction(action, to: button.target, from: button)
      else { fatalError("cannot press \(name)") }
    }
    until("the subtitle is \(window.subtitle)") { window.subtitle == "12 left" }
    press("Review", in: window)
    guard let skip = window.toolbar?.items.first(where: { $0.label == "Skip" }), !skip.isEnabled
    else { fatalError("no dimmed Skip in the toolbar") }
    until("the count stays") { shown("11 due") && window.subtitle == "11 left" }
    guard window.toolbar?.items.contains(where: { $0.label == "Send" }) == false
    else { fatalError("the toolbar shows a button of the hidden page") }
    func find(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    let tips = find("tips")
    let keys = find("keys")
    guard let panel = host.views[tips], let dialogs = host.dialogHostStorage as? MacDialogHost
    else { fatalError("missing tips") }
    precondition(host.performAccessiblePress(find("peek")))
    RunLoop.main.run(until: Date().addingTimeInterval(0.2))
    guard !dialogs.isOpenDialog(tips) else { fatalError("a dimmed button opened the tips") }
    let background = ProcessInfo.processInfo.arguments.contains("--exact-background")
    func frame(_ view: NSView) -> NSRect {
      view.window?.convertToScreen(view.convert(view.bounds, to: nil)) ?? .null
    }
    press("Keys", in: window)
    until("the keys stay closed") { dialogs.isOpenDialog(keys) }
    let count = frame(host.views[find("count")]!)
    func keysAt() -> NSRect { frame(host.views[keys]!) }
    until("the keys are at \(keysAt()), not at \(count)") {
      keysAt().minX < count.maxX && keysAt().maxX > count.minX && keysAt().maxY <= count.minY
    }
    press("Review", in: window)
    until("without the count the keys are at \(keysAt())") {
      dialogs.isOpenDialog(keys) && (background || host.views[keys]!.window?.isVisible == true)
        && keysAt().maxX > window.frame.maxX - 40 && keysAt().maxY > window.frame.maxY - 100
    }
    press("Tips", in: window)
    until("the tips stay closed") {
      dialogs.isOpenDialog(tips) && (background || panel.window?.isVisible == true)
    }
    let page = window.convertToScreen(window.contentLayoutRect)
    let shownAt = frame(panel)
    if background {
      // A capture draws the panel in the page, under the end of the title bar.
      guard abs(shownAt.maxX - page.maxX) <= 8, abs(shownAt.maxY - page.maxY) <= 8
      else { fatalError("the tips are at \(shownAt) in \(page)") }
    } else {
      guard panel.window !== window, let button = item("Tips", in: window)?.view,
        shownAt.maxY < frame(button).minY, shownAt.maxY > page.maxY - 30,
        shownAt.minX < frame(button).midX, shownAt.maxX > frame(button).midX
      else { fatalError("the tips are at \(shownAt) in \(page)") }
    }
    dialogs.dismissDialog(tips, notifyClose: true)
    dialogs.dismissDialog(keys, notifyClose: true)
    guard host.performAccessiblePress(find("note")) else { fatalError("cannot open the note") }
    until("no sheet") { host.routeSheets.front != nil }
    let sheet = host.routeSheets.front
    until("the sheet is called \(sheet?.title ?? "nothing")") { sheet?.title == "Note" }
    guard window.subtitle == "10 left"
    else { fatalError("under the sheet the subtitle is \(window.subtitle)") }
    press("Done", in: sheet)
    until("the sheet stays") { host.routeSheets.front == nil }
  }
}
