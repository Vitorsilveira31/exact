extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func turn() { RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02)) }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline { fatalError("\(label): \(text("log")) \(text("popup"))") }
        turn()
      }
    }
    func move(_ name: String?) {
      guard let name else { return precondition(window.makeFirstResponder(nil)) }
      let view = host.views[find(name)!]!
      let target = (view as? SceneTextAreaScroll)?.textArea ?? view
      guard window.makeFirstResponder(target) else { fatalError("\(name) refuses the focus") }
    }
    var log = "Log:"
    func hear(_ events: String, _ label: String) {
      log += events
      until("\(label) sends\(events)") { text("log") == log }
      // Nothing comes twice.
      for _ in 0..<3 { turn() }
      if text("log") != log { fatalError("\(label) sends \(text("log"))") }
    }
    until("mount") { find("popup") != nil }
    if !window.isKeyWindow { window.becomeKey() }
    move("first")
    hear(" +first<none", "the first focus")
    move("second")
    hear(" -first>second+ +second<first+", "a move inside")
    move("first")
    hear(" -second>first+ +first<second+", "a move back")
    move("outside")
    hear(" -first>outside", "a move out")
    move("first")
    hear(" +first<outside", "a move in")
    move("end")
    move("second")
    hear(" -first>end +second<end", "two moves through a button in one turn")
    move("pad")
    hear(" -second>pad", "a move to a box")
    move("first")
    hear(" +first<pad", "a move from a box")
    // The field keeps the focus while its window is in the background.
    window.resignKey()
    window.becomeKey()
    hear("", "another window")
    move(nil)
    hear(" -first>none", "a loss")
    move("second")
    hear(" +second<none", "a gain after a loss")
    guard host.performAccessiblePress(find("end")!) else { fatalError("no End") }
    hear(" -second>none", "blur()")
    move("name")
    move("city")
    for _ in 0..<5 { turn() }
    until("the popup stays open") { text("popup") == "Popup open" }
    move("outside")
    until("the popup closes") { text("popup") == "Popup closed" }
    hear("", "the popup")
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs
    window.orderFront(nil)
    precondition(host.performAccessiblePress(find("panelButton")!))
    until("popover") {
      find("start").flatMap { host.views[$0]?.window } === macInputWindow(host)
        && macInputWindow(host) !== window
    }
    let start = host.views[find("start")!]!
    let panel = start.window!
    precondition(panel.makeFirstResponder(start) && panel.firstResponder === start)
    precondition(panel.makeFirstResponder(host.views[find("destination")!]))
    until("a move from a button in a popover") { text("log").hasSuffix(" +destination<start") }
    precondition(panel.makeFirstResponder(host.views[find("done")!]))
    until("a move within the popover group") {
      text("log").hasSuffix(" -destination>done+ +done<destination+")
    }
    precondition(host.performAccessiblePress(find("done")!))
    until("popover closes") { macInputWindow(host) === window }
    guard host.performAccessiblePress(find("options")!) else { fatalError("no Options") }
    until("sheet") { find("from").flatMap { host.views[$0]?.window?.sheetParent } === window }
    let button = host.views[find("from")!]!
    let sheet = button.window!
    precondition((sheet is NSPanel) == expectsWorker)
    precondition(sheet.makeFirstResponder(button) && sheet.firstResponder === button)
    precondition(sheet.makeFirstResponder(host.views[find("to")!]))
    until("a move from a button in a sheet") { text("log").hasSuffix(" +to<from") }
  }
}
