extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing swipe window or wrong engine")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func log() -> String { find("log").flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(15)
      while !ready() {
        if Date() > deadline { fatalError("waiting for \(label): \(log())") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    until("the rows") { find("Resized") != nil }
    // No event loop has run. If a wheel is the first to ask for events, AppKit can lock up.
    _ = NSApp.nextEvent(matching: .any, until: nil, inMode: .default, dequeue: false)
    if !window.isKeyWindow { window.becomeKey() }

    /// The scroll of a row's swipe. Its content can be a row without a view.
    func swipe(_ name: String) -> SceneScrollView {
      var id = find(name)
      while let at = id {
        if let scroll = host.views[at] as? SceneScrollView { return scroll }
        id = host.snapshot.flatMap { UInt32(exactly: $0.parent(at)) }
      }
      fatalError("no swipe around \(name)")
    }
    func wheel(_ name: String, _ phase: CGScrollPhase, _ x: CGFloat) {
      let raw = CGEvent(
        scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 2, wheel1: 0,
        wheel2: Int32(x), wheel3: 0)!
      raw.setIntegerValueField(.scrollWheelEventScrollPhase, value: Int64(phase.rawValue))
      swipe(name).scrollWheel(with: NSEvent(cgEvent: raw)!)
    }
    func wait() { RunLoop.main.run(until: Date().addingTimeInterval(0.05)) }
    func drag(_ name: String, _ x: CGFloat) {
      wheel(name, .began, x / 4)
      for _ in 1...3 {
        wait()
        wheel(name, .changed, x / 4)
      }
      wait()
      wheel(name, .ended, 0)
    }
    /// AppKit recognizes no click in a window that is not on screen, so call the recognizer's action.
    /// `Pull.swift` sends the events.
    func click(_ name: String) {
      let clicks = host.pointerRoot.gestureRecognizers.filter { $0 is NSClickGestureRecognizer }
      for click in clicks { NSApp.sendAction(click.action!, to: click.target, from: click) }
      if name != "away" && !host.performAccessiblePress(find(name)!) { fatalError("no \(name)") }
    }
    var expected = "log"
    func logs(_ more: String, line: Int = #line) {
      expected += more
      until("line \(line) to log \(expected)") { log() == expected }
    }

    // A drag that opens nothing says nothing, also while it passes over the actions.
    wheel("Eggs", .began, -60)
    wait()
    wheel("Eggs", .changed, 55)
    wait()
    wheel("Eggs", .ended, 0)
    // This one ends at the full width of Delete, where its last step left the row.
    drag("Eggs", -120)
    logs(" Eggs:open")
    drag("Eggs", 20)
    drag("Oats", -120)
    logs(" Eggs:closed Oats:open")
    click("away")
    logs(" Oats:closed")
    drag("Oats", -120)
    logs(" Oats:open")
    drag("Oats", 120)
    logs(" Oats:closed")
    drag("Eggs", -120)
    logs(" Eggs:open")
    click("Eggs-delete")
    until("Eggs to go") { find("Eggs") == nil }
    logs(" Eggs:closed")
    drag("Plums", -swipe("Plums").bounds.width * 0.8)
    until("Plums to go") { find("Plums") == nil }

    for row in ["ltr", "rtl"] {
      for x: CGFloat in [150, -170] {
        drag(row, x)
        logs(" \(row):open")
        click("away")
        logs(" \(row):closed")
      }
    }
    drag("ltr", 150)
    logs(" ltr:open")
    click("pin-ltr")
    until("the choice") { log().contains("ltr!") }
    let ends = [" ltr! ltr:closed", " ltr:closed ltr!"].map { expected + $0 }
    until("the choice to close the row") { ends.contains(log()) }
    expected = log()

    drag("Dal", 120)
    logs(" Dal:open")
    click("away")
    logs(" Dal:closed")
    let closed = swipe("ltr").contentView.scrollPosition.x
    drag("ltr", -170)
    logs(" ltr:open")
    let page = swipe("page")
    page.contentView.scroll(to: NSPoint(x: 0, y: 40))
    logs(" ltr:closed")
    page.contentView.scroll(to: .zero)
    wait()
    guard swipe("ltr").contentView.scrollPosition.x == closed else {
      fatalError("the page left the actions visible")
    }

    // Independent scrollers can report their final positions in either order.
    func writes(_ more: String) {
      let words = more.split(separator: " ").sorted()
      until("the reports" + more) {
        let value = log()
        return value.hasPrefix(expected)
          && value.dropFirst(expected.count).split(separator: " ").sorted() == words
      }
      expected = log()
    }
    drag("Moved", -120)
    logs(" Moved:open")
    writes(" Moved:closed direct:40 smooth:40")
    drag("Resized", -120)
    logs(" end! Resized:open")
    wheel("Resized", .began, 20)
    wait()
    writes(" Resized:closed direct:0 smooth:0")
    click("expose")
    logs(" Moved:open")
    page.contentView.scroll(to: NSPoint(x: 0, y: 40))
    logs(" Moved:closed")
    page.contentView.scroll(to: .zero)

    // AppKit scrolls the row of a list itself, from the window server's events.
    func slide(_ name: String, from start: CGFloat, to end: CGFloat) {
      let row = swipe(name)
      let center = NotificationCenter.default
      center.post(name: NSScrollView.willStartLiveScrollNotification, object: row)
      for part in [0.5, 1] {
        row.contentView.scroll(to: NSPoint(x: start + (end - start) * part, y: 0))
        center.post(name: NSScrollView.didLiveScrollNotification, object: row)
        wait()
      }
      center.post(name: NSScrollView.didEndLiveScrollNotification, object: row)
    }
    slide("Map", from: 0, to: 80)
    logs(" Map:open")
    slide("Map", from: 80, to: 0)
    logs(" Map:closed")
    slide("Rye", from: 0, to: 80)
    logs(" Rye:open")
    click("Rye-delete")
    logs(" Rye! Rye:closed")
    for _ in 1...10 { wait() }
    if log() != expected { fatalError("a row said something twice: \(log())") }
  }
}
