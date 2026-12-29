extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func page() -> String { find("log").flatMap { host.snapshot?.text($0) } ?? "no log" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline { fatalError("\(label): \(page()) \(events())") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func search() -> NSSearchField? {
      window.toolbar?.items.lazy.compactMap { ($0 as? NSSearchToolbarItem)?.searchField }.first
    }
    until("search field") { search()?.window === window && find("find") != nil }
    if !window.isKeyWindow { window.becomeKey() }
    func events() -> String { find("events").flatMap { host.snapshot?.text($0) } ?? "" }
    guard host.focusMacNodeById(find("body")!, notifyEngine: true),
      host.focusMacNodeById(find("find")!, notifyEngine: true)
    else { fatalError("the search did not take focus from the body") }
    until("both ends of the move to search") { events() == ">find<body" }
    guard host.focusMacNodeById(find("plain")!, notifyEngine: true),
      let item = window.toolbar?.items.last as? NSSearchToolbarItem
    else { fatalError("no toolbar search") }
    item.beginSearchInteraction()
    until("search from a field without a listener") { events() == ">find<body<plain" }
    for (id, expected) in [("unlock", "<unlock"), ("back", ">find<back")] {
      let before = events()
      let button = host.views[find(id)!]!
      precondition(window.makeFirstResponder(button) && window.firstResponder === button)
      item.beginSearchInteraction()
      until("search from \(id)") { events() == before + expected }
    }
    guard let field = search(), let editor = field.currentEditor() as? NSTextView
    else { fatalError("the search did not start an edit") }
    editor.setSelectedRange(NSRange(location: 4, length: 3))
    editor.setMarkedText(
      "か", selectedRange: NSRange(location: 1, length: 0),
      replacementRange: NSRange(location: NSNotFound, length: 0))
    let told = "Log:start one two|two;end one か|か;"
    until("the end of a disabled search") { page() == told }
    if field.isEnabled { fatalError("the search is still enabled") }
    guard host.performAccessiblePress(find("unlock")!) else { fatalError("no unlock") }
    // The field sends the text that it kept.
    until("the kept text") { page() == told + "input one か;" }
    if search()?.isEnabled != true { fatalError("the search is still disabled") }
    guard host.focusMacNodeById(find("find")!, notifyEngine: true),
      let search = search() as? MacHeaderSearch, let next = search.currentEditor() as? NSTextView
    else { fatalError("the search did not resume editing") }
    next.setSelectedRange(NSRange(location: 4, length: 1))
    next.setMarkedText(
      "字", selectedRange: NSRange(location: 1, length: 0),
      replacementRange: NSRange(location: NSNotFound, length: 0))
    until("the controlled search") {
      page() == told + "input one か;start one か|か;end one 字|字;"
        && !search.isEnabled && search.stringValue == "server"
    }
    if expectsWorker {
      // Replay a completion that settled after the toolbar applied its last scene.
      search.applyControlledValue("one 字")
      host.pendingCompletions.fields[search.nodeId] = .init(
        field: search, generation: search.generation)
      search.owner = nil
      host.pendingCompletions.retry(host)
      if search.stringValue != "one 字" { fatalError("retry wrote without an owner") }
      search.owner = host
      host.pendingCompletions.retry(host)
      if search.stringValue != "server" { fatalError("retry kept \(search.stringValue)") }
    }
    window.orderOut(nil)
  }
}
