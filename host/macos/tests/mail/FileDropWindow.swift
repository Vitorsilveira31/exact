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
    until("target") { find("target").flatMap { host.views[$0] } != nil }
    let pane = host.views[find("pane")!] as! NSScrollView
    pane.contentView.scroll(to: NSPoint(x: 0, y: 560))
    pane.reflectScrolledClipView(pane.contentView)

    let manager = FileManager.default
    let folder = manager.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    try! manager.createDirectory(at: folder, withIntermediateDirectories: false)
    let sources = ["b.txt", "a b.txt", "c.txt"].map { folder.appendingPathComponent($0) }
    for url in sources { try! Data(url.lastPathComponent.utf8).write(to: url) }
    let drag = FileDrag()
    drag.draggingDestinationWindow = window

    // A folder refuses the whole selection.
    drag.draggingLocation = center("target")
    drag.offer([sources[0], folder])
    precondition(host.draggingEntered(drag) == [] && !host.performDragOperation(drag))
    // The space under the target belongs to the same scroller but takes nothing.
    drag.offer(sources)
    drag.draggingLocation.y -= 70
    precondition(host.draggingEntered(drag) == [])

    drag.draggingLocation = center("target")
    precondition(host.draggingUpdated(drag) == .copy)
    until("hover") { text("over") == "Files:0" }
    precondition(host.performDragOperation(drag))
    host.draggingEnded(drag)
    until("drop") { text("drops") == "1" }
    let temporary = manager.temporaryDirectory.appendingPathComponent(
      Bundle.main.bundleIdentifier!)
    let copies = text("names")!.split(separator: ",").map {
      precondition($0.hasPrefix("app:/tmp/picked/"))
      return temporary.appendingPathComponent(String($0.dropFirst("app:/tmp/".count)))
    }
    let contents = copies.map { try? String(contentsOf: $0, encoding: .utf8) }
    guard contents == ["b.txt", "a b.txt", "c.txt"] else { fatalError("copied \(contents)") }
    // The app's module reads the first file in the drop action.
    until("read") { text("contents") == "b.txt" }

    host.teardownForTermination()
    until("removal") {
      (try? manager.contentsOfDirectory(
        atPath: temporary.appendingPathComponent("picked").path)) == []
    }
  }
}
