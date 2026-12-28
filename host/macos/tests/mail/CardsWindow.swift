extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing card window or wrong engine")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func check(_ ok: Bool, _ message: @autoclosure () -> String) {
      if !ok { fatalError(message()) }
    }
    func view(_ name: String) -> NSView {
      guard let view = find(name).flatMap({ host.views[$0] }) else { fatalError("no view \(name)") }
      return view
    }
    func scroll(_ name: String) -> SceneScrollView {
      guard let scroll = view(name).enclosingScrollView as? SceneScrollView else {
        fatalError("no swipe around \(name)")
      }
      return scroll
    }
    func at(_ view: NSView) -> NSPoint {
      view.convert(NSPoint(x: view.bounds.midX, y: view.bounds.midY), to: nil)
    }
    func edge(_ name: String) -> CGFloat { view(name).convert(NSPoint.zero, to: nil).x }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(15)
      while !ready() {
        if Date() > deadline {
          fatalError("waiting for \(label), cards at \(["A short story", "An essay"].map(edge))")
        }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func wheel(_ point: NSPoint, _ phase: CGScrollPhase, _ x: CGFloat, _ y: CGFloat = 0) {
      let raw = CGEvent(
        scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 2, wheel1: Int32(y),
        wheel2: Int32(x), wheel3: 0)!
      raw.setIntegerValueField(.scrollWheelEventScrollPhase, value: Int64(phase.rawValue))
      host.contentHit(at: point)!.scrollWheel(with: NSEvent(cgEvent: raw)!)
    }
    func swipe(_ name: String, _ x: CGFloat, _ y: CGFloat = 0) {
      let point = at(scroll(name))
      // AppKit reads the rest of a gesture from the window server, not from these calls.
      wheel(point, .began, x, y)
      wheel(point, .ended, 0)
    }
    func actions(_ name: String) -> [NSAccessibilityCustomAction] {
      let elements = scroll(name).flippedDoc.accessibilityChildren() ?? []
      let first = elements.first as? NSAccessibilityProtocol
      return first?.accessibilityCustomActions() ?? []
    }

    until("the cards") { find("A review") != nil }
    // No event loop has run. If a wheel is the first to ask for events, AppKit can lock up.
    _ = NSApp.nextEvent(matching: .any, until: nil, inMode: .default, dequeue: false)
    if !window.isKeyWindow { window.becomeKey() }
    let cards = ["A short story", "An essay", "A poem"]
    let closed = edge(cards[0])
    let width = view("\(cards[0])-delete").frame.width
    func open(_ name: String) -> Bool { abs(edge(name) - (closed - width)) < 1 }
    func shut(_ name: String) -> Bool { abs(edge(name) - closed) < 1 }
    check(cards.allSatisfy { shut($0) } && width > 40, "a card starts open")
    let shadow = appOuterShadowCarriers(host, scroll(cards[0]).nodeId)
    check(shadow.count == 1, "the card has \(shadow.count) shadows")

    swipe(cards[0], -60)
    until("the first card's Delete") { open(cards[0]) }
    swipe(cards[1], -60)
    until("the second card's Delete") { open(cards[1]) && shut(cards[0]) }

    let page = scroll(cards[0]).enclosingScrollView as! SceneScrollView
    swipe(cards[0], 0, -80)
    until("the queue to scroll") { page.contentView.bounds.minY > 40 && shut(cards[0]) }

    swipe(cards[2], -scroll(cards[2]).bounds.width * 0.7)
    until("a full swipe to delete") { find(cards[2]) == nil }
    until("Delete for VoiceOver") { actions(cards[1]).map(\.name) == ["Delete"] }
    check(actions(cards[1])[0].handler?() == true, "Delete refused")
    until("VoiceOver's Delete") { find(cards[1]) == nil }
    check(find(cards[0]) != nil && shut(cards[0]), "another card went")
  }
}
