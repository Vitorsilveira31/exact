extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView,
      let windows = windowRegistryStorage as? MacWindowRegistry, macCoreOffMain == expectsWorker
    else { fatalError("missing app or wrong window owner") }
    var closed: [ObjectIdentifier] = []
    let watch = NotificationCenter.default.addObserver(
      forName: NSWindow.willCloseNotification, object: nil, queue: nil
    ) { note in
      if let window = note.object as? ExactWindow { closed.append(ObjectIdentifier(window)) }
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(20)
      while !ready() {
        if Date() > deadline {
          fatalError("waiting for \(label), \(windows.liveCount) windows, \(closed.count) closed")
        }
        window.layoutIfNeeded()
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func press(_ name: String, in view: SessionView) {
      var node: UInt32?
      until(name) {
        view.window?.layoutIfNeeded()
        node = view.testIds.first { $0.value == name }?.key
        return node.map { view.performAccessiblePress($0) } ?? false
      }
    }
    func another(_ id: UInt64) -> SessionView {
      press("another", in: host)
      until("window \(id)") { windows.findWindow(sessionId: id, targetId: nil) != nil }
      return windows.findWindow(sessionId: id, targetId: nil)!.sessionView!
    }
    func ends(_ view: SessionView, _ way: String, by act: (() -> Void)? = nil) {
      let ending = ObjectIdentifier(view.window!)
      let count = closed.count
      if let act { act() } else { press(way, in: view) }
      until("\(way) to close its window") { closed.count > count && view.session == nil }
      guard closed.count == count + 1, closed.last == ending, windows.liveCount == 1,
        !host.retired, window.sheets.isEmpty
      else { fatalError("\(way) closed \(closed.count - count) windows") }
    }

    ends(another(2), "done-1")

    let asking = another(3)
    press("ask", in: asking)
    until("dialog") { appOpenDialogsCount(asking) > 0 }
    press("dismiss", in: asking)
    until("dialog to end") { appOpenDialogsCount(asking) == 0 }
    guard windows.liveCount == 2 else { fatalError("closing a dialog closed its window") }
    press("ask", in: asking)
    until("dialog again") { appOpenDialogsCount(asking) > 0 }
    ends(asking, "dialog-done")

    let warned = another(4)
    press("warn", in: warned)
    func button(in view: NSView?) -> NSButton? {
      guard let view else { return nil }
      if let button = view as? NSButton, button.title == "Close anyway" { return button }
      return view.subviews.lazy.compactMap { button(in: $0) }.first
    }
    until("alert") { button(in: warned.window?.attachedSheet?.contentView) != nil }
    let anyway = button(in: warned.window?.attachedSheet?.contentView)!
    ends(warned, "the alert") { anyway.performClick(nil) }

    let presenting = another(5)
    press("present", in: presenting)
    until("modal page") { presenting.window?.attachedSheet != nil }
    ends(presenting, "sheet-done")

    guard applicationShouldTerminateAfterLastWindowClosed(NSApp) else {
      fatalError("the app would go on without a window")
    }
    // The first action draws nothing, the second one a new number.
    var last = host
    for (way, id) in [("next", UInt64(6)), ("last", 7)] {
      let ending = last
      press(way, in: ending)
      until("window after \(way)") {
        ending.retired && windows.liveCount == 1
          && windows.findWindow(sessionId: id, targetId: nil) != nil
      }
      last = windows.findWindow(sessionId: id, targetId: nil)!.sessionView!
    }
    press("inbox", in: last)
    until("replacement main") { windows.liveCount == 2 }
    let inbox = windows.findWindow(sessionId: 8, targetId: nil)!.sessionView!
    until("replacement page") { inbox.firstFrameTime != nil }
    press("inbox", in: last)
    until("second link") { macLocalTurnsSettled(last) }
    precondition(windows.liveCount == 2, "second link left \(windows.liveCount) windows")
    precondition(
      windows.findWindow(sessionId: 0, targetId: "exact:window:main") === inbox.window,
      "lost replacement main")
    press("done-0", in: inbox)
    until("inbox closed") { inbox.retired && windows.liveCount == 1 }
    press("done-0", in: last)
    until("last window") { last.retired && windows.liveCount == 0 }
    NotificationCenter.default.removeObserver(watch)
    print("Checked close() from a row, a dialog, an alert, a modal page and the last window")
  }
}
