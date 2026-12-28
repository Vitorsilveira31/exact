extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String? { find(name).flatMap { host.snapshot?.text($0) } }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > limit {
          fatalError("no \(label): \(text("drops") ?? "nil") \(text("over") ?? "nil")")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func center(_ name: String) -> NSPoint {
      let view = host.views[find(name)!]!
      let shown = view.visibleRect
      precondition(shown.height > 20, "\(name) is not in view")
      return view.convert(NSPoint(x: shown.midX, y: shown.midY), to: nil)
    }
    until("target") { find("A").flatMap { host.views[$0] } != nil }
    let pane = host.views[find("pane")!] as! NSScrollView
    pane.contentView.scroll(to: NSPoint(x: 0, y: 560))
    pane.reflectScrolledClipView(pane.contentView)

    let manager = FileManager.default
    let folder = manager.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    try! manager.createDirectory(at: folder, withIntermediateDirectories: false)
    defer { try? manager.removeItem(at: folder) }
    let sources = ["b.csv", "a b.csv", "c.csv"].map { folder.appendingPathComponent($0) }
    for url in sources { try! Data(url.lastPathComponent.utf8).write(to: url) }
    let book = folder.appendingPathComponent("book.epub")
    try! Data().write(to: book)
    let drag = FileDrag()
    drag.draggingDestinationWindow = window
    defer { drag.draggingPasteboard.releaseGlobally() }

    // One folder or a mismatched type refuses the whole selection.
    drag.draggingLocation = center("A")
    for other in [folder, book] {
      drag.offer([sources[0], other])
      precondition(host.draggingEntered(drag) == [] && !host.performDragOperation(drag))
    }
    // The space under the target belongs to the same scroller but takes nothing.
    drag.offer(sources)
    drag.draggingLocation.y -= 70
    precondition(host.draggingEntered(drag) == [])

    drag.draggingLocation = center("A")
    drag.offer([sources[0], folder.appendingPathComponent("gone.csv")])
    precondition(host.draggingEntered(drag) == .copy)
    precondition(host.performDragOperation(drag))
    host.draggingEnded(drag)
    until("failure") { text("failures") == "copy-failed" && text("over") == "" }
    precondition(text("drops") == "" && text("names") == "")

    drag.offer(sources)
    precondition(host.draggingEntered(drag) == .copy)
    until("hover") { text("over") == "Files:0" }
    drag.draggingLocation = center("A")
    precondition(host.performDragOperation(drag))
    host.draggingEnded(drag)
    // Scroll before yielding the main actor to the copy task.
    pane.contentView.scroll(to: NSPoint(x: 0, y: 700))
    pane.reflectScrolledClipView(pane.contentView)
    precondition(center("B") == drag.draggingLocation)
    until("drop") { text("drops") == "A" }
    precondition(text("failures") == "copy-failed")
    let temporary = manager.temporaryDirectory.appendingPathComponent(
      Bundle.main.bundleIdentifier!)
    let copies = text("names")!.split(separator: ",").map {
      precondition($0.hasPrefix("app:/tmp/picked/"))
      return temporary.appendingPathComponent(String($0.dropFirst("app:/tmp/".count)))
    }
    // The reader releases the first pick while its private copy is open.
    until("read") { text("contents") == "b.csv" }
    precondition(!manager.fileExists(atPath: copies[0].path))
    let contents = copies.dropFirst().map { try? String(contentsOf: $0, encoding: .utf8) }
    guard contents == ["a b.csv", "c.csv"] else { fatalError("copied \(contents)") }

    host.teardownForTermination()
    until("removal") {
      (try? manager.contentsOfDirectory(
        atPath: temporary.appendingPathComponent("picked").path)) == []
    }
  }
}
