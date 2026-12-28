private final class TestScroller: NSScroller {
  var part = NSScroller.Part.incrementPage
  override var hitPart: NSScroller.Part { part }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    precondition(macCoreOffMain == expectsWorker)
    func node(_ id: String) -> UInt32? { host.testIds.first { $0.value == id }?.key }
    func expect(_ trace: String) {
      let deadline = Date().addingTimeInterval(10)
      var label = ""
      repeat {
        window.layoutIfNeeded()
        label = node("report").flatMap { host.snapshot?.text($0) } ?? ""
        if label == "Events\(trace)" { return }
        RunLoop.main.run(mode: .default, before: deadline)
      } while Date() < deadline
      fatalError("expected Events\(trace), got \(label) \(host.sessionError())")
    }

    expect("")
    let notes = host.views[node("notes")!] as! SceneScrollView
    let page = host.views[node("page")!] as! SceneScrollView
    let center = NotificationCenter.default
    func begin(_ view: SceneScrollView, _ event: NSEvent) {
      NSApp.postEvent(event, atStart: true)
      _ = NSApp.nextEvent(
        matching: .init(rawValue: 1 << event.type.rawValue), until: .distantPast,
        inMode: .default, dequeue: true)
      precondition(NSApp.currentEvent?.type == event.type)
      center.post(name: NSScrollView.willStartLiveScrollNotification, object: view)
    }
    func wheel(_ phase: CGScrollPhase?, _ momentum: CGMomentumScrollPhase = .none) -> NSEvent {
      let raw = CGEvent(
        scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1,
        wheel1: -12, wheel2: 0, wheel3: 0)!
      raw.setIntegerValueField(.scrollWheelEventScrollPhase, value: Int64(phase?.rawValue ?? 0))
      raw.setIntegerValueField(.scrollWheelEventMomentumPhase, value: Int64(momentum.rawValue))
      return NSEvent(cgEvent: raw)!
    }
    let down = NSEvent.mouseEvent(
      with: .leftMouseDown, location: .zero, modifierFlags: [], timestamp: 0,
      windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: 1, pressure: 0)!
    let key = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
      windowNumber: window.windowNumber, context: nil, characters: "\u{F72D}",
      charactersIgnoringModifiers: "\u{F72D}", isARepeat: false, keyCode: 121)!
    let scroller = TestScroller(frame: NSMakeRect(0, 0, 12, 200))
    page.verticalScroller = scroller
    for event in [down, key, wheel(nil), wheel(nil, .begin)] {
      begin(page, event)
      center.post(name: NSScrollView.didEndLiveScrollNotification, object: page)
    }
    begin(notes, wheel(.began))
    notes.contentView.scrollToPosition(CGPoint(x: 0, y: 32))
    center.post(name: NSScrollView.didEndLiveScrollNotification, object: notes)
    expect("NM")

    precondition(host.performAccessiblePress(node("more")!))
    expect("NMM")
    scroller.part = .knob
    begin(page, down)
    expect("NMM")
    page.contentView.scrollToPosition(.zero)
    center.post(name: NSScrollView.didEndLiveScrollNotification, object: page)
    expect("NMMPM")
  }
}
