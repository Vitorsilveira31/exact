// AppKit's tracking loop waits for hardware input. Replay the clip movement and
// notifications on the view that received the routed event.
class ReplayScrollView: NSScrollView {
  var elastic: NSClipView?
  override var contentView: NSClipView {
    get { elastic ?? super.contentView }
    set { super.contentView = newValue }
  }

  override func scrollWheel(with event: NSEvent) {
    let center = NotificationCenter.default
    if event.phase == .began {
      center.post(name: NSScrollView.willStartLiveScrollNotification, object: self)
    }
    if event.scrollingDeltaY != 0 {
      var point = contentView.scrollPosition
      point.y -= event.scrollingDeltaY
      contentView.scrollToPosition(point)
      center.post(name: NSScrollView.didLiveScrollNotification, object: self)
    }
    if event.momentumPhase == .ended || event.phase == .cancelled {
      center.post(name: NSScrollView.didEndLiveScrollNotification, object: self)
    }
  }
}

private final class ElasticClip: NSClipView {
  override func constrainBoundsRect(_ rect: NSRect) -> NSRect { rect }
}

// Outside the content, only the application's local monitor sees the momentum event.
private final class Coast: NSEvent {
  weak var receiver: NSWindow?
  override var window: NSWindow? { receiver }
  override var windowNumber: Int { receiver?.windowNumber ?? 0 }
  override var locationInWindow: NSPoint { NSPoint(x: -10, y: -10) }
  override var type: NSEvent.EventType { .scrollWheel }
  override var phase: NSEvent.Phase { [] }
  override var momentumPhase: NSEvent.Phase { .began }
  override var scrollingDeltaX: CGFloat { 0 }
  override var scrollingDeltaY: CGFloat { 0 }
  override var modifierFlags: NSEvent.ModifierFlags { [] }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong owner")
    }
    window.layoutIfNeeded()
    func id(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func status() -> String { id("status").flatMap { host.snapshot?.text($0) } ?? "missing" }
    func trace() -> String { id("trace").flatMap { host.snapshot?.text($0) } ?? "missing" }
    func check(_ ok: Bool, _ label: String) {
      precondition(ok, "\(label) \(status()) \(trace())")
    }
    func awaitStatus(_ expected: String, when ready: () -> Bool = { true }) {
      let deadline = Date().addingTimeInterval(4)
      while !ready() || status() != expected {
        if Date() > deadline { fatalError("expected \(expected), saw \(status()) \(trace())") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    awaitStatus("0/0/0/0/visible")
    let outer = host.views[id("outer")!] as! SceneScrollView
    let inner = host.views[id("inner")!] as! SceneScrollView
    precondition(host.performAccessiblePress(id("button")!))
    awaitStatus("0/0/0/0/visible") { outer.mainAxis().offset > 10 }
    let destination = outer.mainAxis().position
    outer.revealPosition(.zero)
    host.flushMacScrollReports()

    func wheel(
      _ view: SceneScrollView, _ phase: CGScrollPhase?, _ delta: Int32,
      _ momentum: CGMomentumScrollPhase = .none
    ) {
      let raw = CGEvent(
        scrollWheelEvent2Source: nil, units: phase == nil && momentum == .none ? .line : .pixel,
        wheelCount: 1, wheel1: delta, wheel2: 0, wheel3: 0)!
      raw.setIntegerValueField(.scrollWheelEventScrollPhase, value: Int64(phase?.rawValue ?? 0))
      raw.setIntegerValueField(.scrollWheelEventMomentumPhase, value: Int64(momentum.rawValue))
      view.scrollWheel(with: NSEvent(cgEvent: raw)!)
    }
    wheel(inner, .began, 0)
    wheel(inner, .changed, -32)
    if !macCoreOffMain {
      check(
        host.scrollReports.pending[inner.nodeId]?.target.revision == host.snapshot?.header.revision,
        "start revision")
    }
    wheel(inner, .cancelled, 0)
    awaitStatus("0/0/0/1/visible") { !inner.isLiveScrolling && trace().contains("E") }
    check(id("toolbar") == nil && trace() == "SME|0/32/still", "toolbar")
    inner.revealPosition(CGPoint(x: 0, y: inner.contentView.scrollRange.height))
    wheel(inner, .began, 0)
    wheel(inner, .changed, -Int32(destination.y))
    precondition(outer.mainAxis().position == destination)
    wheel(inner, .ended, 0)
    let coast = Coast()
    coast.receiver = window
    NSApp.sendEvent(coast)
    awaitStatus("1/1/1/1/hidden")
    wheel(inner, nil, 0, .end)
    awaitStatus("1/1/1/1/hidden") { !outer.isLiveScrolling }
    wheel(outer, nil, 1)
    wheel(outer, nil, 1)
    awaitStatus("2/2/1/1/hidden") { !outer.isLiveScrolling }

    let center = NotificationCenter.default
    center.post(name: NSScrollView.willStartLiveScrollNotification, object: outer)
    outer.contentView.scrollToPosition(CGPoint(x: 0, y: 24))
    awaitStatus("3/2/1/1/hidden")
    center.post(name: NSScrollView.didEndLiveScrollNotification, object: outer)
    awaitStatus("3/3/1/1/hidden")

    let key = String(NSEvent.SpecialKey.pageUp.unicodeScalar)
    inner.flippedDoc.keyDown(
      with: NSEvent.keyEvent(
        with: .keyDown, location: .zero, modifierFlags: [],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, characters: key, charactersIgnoringModifiers: key, isARepeat: false,
        keyCode: 116)!)
    awaitStatus("3/3/1/2/hidden") { trace().contains("E") }
    check(trace().hasPrefix("SME|"), "Page Up")
    wheel(inner, nil, 1)
    awaitStatus("3/3/1/3/hidden") { !inner.isLiveScrolling && trace().contains("E") }
    check(trace().hasPrefix("SME|"), "one tick")

    func end(_ view: SceneScrollView) {
      center.post(name: NSScrollView.didEndLiveScrollNotification, object: view)
    }
    func start(_ view: SceneScrollView, _ y: CGFloat) {
      center.post(name: NSScrollView.willStartLiveScrollNotification, object: view)
      view.contentView.scrollToPosition(CGPoint(x: 0, y: y))
    }
    let snap = host.views[id("snap")!] as! SceneScrollView
    start(snap, 63)
    wheel(snap, .ended, 0)
    wheel(snap, nil, 0, .begin)
    check(snap.lastReportedOffset == 63, "quiet release")
    awaitStatus("3/3/1/3/hidden") { trace().hasPrefix("SMEE|") }
    check(trace().hasSuffix("|0/63/moving"), "momentum target")
    wheel(snap, nil, 0, .end)
    awaitStatus("3/3/1/3/hidden") { !snap.isLiveScrolling && snap.mainAxis().offset == 80 }
    start(snap, 133)
    end(snap)
    let gliding = snap.lineWheel != nil
    awaitStatus("3/3/1/3/hidden") { !snap.isLiveScrolling && trace().hasPrefix("SMEEE|") }
    check(
      snap.mainAxis().offset == 160
        && trace().hasSuffix(gliding ? "|0/160/moving" : "|0/160/still"), "snap")
    let pages = host.views[id("pages")!] as! SceneScrollView
    start(pages, 63)
    end(pages)
    awaitStatus("3/3/1/3/hidden") { trace().hasPrefix("SMEEEE|") }
    check(
      pages.placement != nil && pages.mainAxis().offset == 80 && trace().hasSuffix("|0/80/still"),
      "list jump")

    wheel(inner, .began, 0)
    wheel(inner, .changed, 12)
    wheel(inner, .ended, 0)
    var turn = false
    DispatchQueue.main.async { turn = true }
    awaitStatus("3/3/1/4/hidden") { turn }
    check(host.scrollState.owner == nil, "lift without momentum")
    end(inner)
    awaitStatus("3/3/1/4/hidden") { trace().hasPrefix("SME|") }

    let plain = host.views[id("plain")!] as! SceneScrollView
    for delta: Int32 in [0, -16] {
      wheel(inner, .began, 10)
      wheel(plain, .began, delta)
      check(host.scrollState.owner == nil, "new gesture \(delta)")
      end(plain)
      end(inner)
    }
    awaitStatus("3/3/1/6/hidden") { trace().hasPrefix("SME|") }

    start(inner, 20)
    inner.elastic = ElasticClip(frame: inner.contentView.frame)
    inner.contentView.setBoundsOrigin(CGPoint(x: -8, y: -12))
    precondition(inner.contentView.scrollPosition.x < 0 && inner.contentView.scrollPosition.y < 0)
    wheel(inner, .cancelled, 0)
    inner.elastic = nil
    awaitStatus("3/3/1/7/hidden") { trace().hasPrefix("SME|") }
    check(trace().hasSuffix("|0/0/still"), "overscroll")

    start(inner, 24)
    awaitStatus("3/3/1/8/hidden") { trace().hasPrefix("SM|") }
    inner.removeFromSuperview()
    check(host.scrollState.owner == nil, "remove owner")
    start(pages, 102)
    pages.resetForRecycle(oldId: pages.nodeId, newId: inner.nodeId, host: host)
    check(host.scrollState.owner == nil, "recycled row")
    check(trace().hasPrefix("SM|"), "no release on removal")
  }
}
