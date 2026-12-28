extension ExactMacAppDelegate {
  /// Follows a mounted page through the presentations that it asks for.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String? { find(name).flatMap { host.snapshot?.text($0) } }
    func view(_ name: String) -> NSView? { find(name).flatMap { host.views[$0] } }
    func say(_ line: String) { FileHandle.standardError.write(Data((line + "\n").utf8)) }
    func state() -> String {
      let sheets = host.routeSheets.windows.count
      let entries = host.snapshot.map { "\($0.entries.count)" } ?? "none"
      return
        "note \(text("note-state") ?? "none") window \(view("note-state")?.window.map { $0 === window ? "main" : "sheet" } ?? "none") sheets \(sheets) attached \(window.attachedSheet != nil) entries \(entries) frame \(view("note")?.frame ?? .zero) home hidden \(view("home")?.isHiddenOrHasHiddenAncestor ?? true) refusal \(host.sessionError())"
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline { fatalError("\(label): \(state())") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
      say("\(label): \(state())")
    }
    func press(_ name: String) {
      guard let id = find(name), host.performAccessiblePress(id) else {
        fatalError("press \(name): \(state())")
      }
    }
    func page(_ label: String, _ expected: String) {
      until(label) {
        text("note-state") == expected && view("note-state")?.window === window
          && window.attachedSheet == nil && host.routeSheets.windows.isEmpty
          && !host.routeSheets.transitioning
          && view("note")?.isHiddenOrHasHiddenAncestor == false
      }
    }
    func sheet(_ label: String, _ expected: String) {
      until(label) {
        guard let front = host.routeSheets.front else { return false }
        return text("note-state") == expected && view("note-state")?.window === front
          && front.sheetParent === window && !host.routeSheets.transitioning
          && view("home")?.isHiddenOrHasHiddenAncestor == false
      }
    }
    until("home") { text("home-state") == "Home 0" }
    press("open")
    page("a pushed page", "Note false 0")
    let draft = view("draft")
    press("change")
    sheet("the page became a sheet", "Note true 0")
    say("same field \(view("draft") === draft)")
    press("tap")
    sheet("the sheet takes a press", "Note true 1")
    press("change")
    page("the sheet became a page", "Note false 1")
    press("tap")
    page("the page takes a press", "Note false 2")
    press("change")
    press("change")
    page("two changes at once", "Note false 2")
    press("change")
    sheet("a sheet again", "Note true 2")
    press("close")
    until("the sheet closed") {
      find("note") == nil && window.attachedSheet == nil && host.routeSheets.windows.isEmpty
        && view("home")?.isHiddenOrHasHiddenAncestor == false
    }
    press("open")
    sheet("a visit that opens as a sheet", "Note true 2")
    press("change")
    page("that sheet became a page", "Note false 2")
    press("close")
    until("the page closed") {
      find("note") == nil && view("home")?.isHiddenOrHasHiddenAncestor == false
    }
  }
}
