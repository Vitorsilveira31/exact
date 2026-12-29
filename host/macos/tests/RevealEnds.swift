import AppKit

var revealAnswers: [String] = []

struct ShownAuthority { let raw = OpaquePointer(bitPattern: 8)! }

extension Snapshot {
  var order: [UInt32] { [1] }
  var authority: ShownAuthority? { ShownAuthority() }
}

/// Whether the engine has a newer scene than the one that is shown.
var sceneMoved = false

func exact_session_native(
  _ session: UnsafeMutableRawPointer, _ target: inout ExactSceneTarget, _ shown: OpaquePointer,
  _ kind: UInt32, _ ticket: UInt64, _ bytes: UnsafePointer<UInt8>?, _ count: Int,
  _ queued: inout Bool
) -> Bool {
  precondition(kind == SceneNativeEvent.revealend.rawValue && target.node == 1)
  queued = !sceneMoved
  guard queued else { return true }
  let outcome = String(decoding: UnsafeBufferPointer(start: bytes, count: count), as: UTF8.self)
  revealAnswers.append("\(ticket) \(outcome)")
  return true
}

func exact_session_run_shown_with_delivery(
  _ session: UnsafeMutableRawPointer, _ ran: inout Bool, _ delivered: inout Bool
) -> Bool {
  ran = true
  delivered = true
  return true
}

// Each way that a followed reveal can end, with AppKit's own clip animation.
MainActor.assumeIsolated {
  let window = NSWindow(
    contentRect: NSMakeRect(100, 100, 400, 300), styleMask: [.borderless], backing: .buffered,
    defer: false)
  let host = SessionView()
  host.testWindow = window
  let scroll = SceneScrollView(nodeId: 3, frame: window.contentView!.bounds)
  scroll.host = host
  host.views[3] = scroll
  window.contentView!.addSubview(scroll)
  scroll.updateExtent(CGSize(width: 400, height: 2000))
  for (id, y) in [(UInt32(11), 0), (12, 250), (13, 900)] {
    host.snapshot!.frames[id] = CGRect(x: 0, y: y, width: 400, height: 40)
    host.snapshot!.parents[id] = 3
  }
  let (instant, smooth): (UInt32, UInt32) = (12, 32 + 12)
  @MainActor func follow(
    _ ticket: UInt32, _ target: UInt32, _ kind: UInt32
  ) {
    var reveal = MacReveal()
    reveal.apply(host, ticket, 100)
    reveal.apply(host, target, kind)
  }
  @MainActor func run(_ seconds: TimeInterval = 2, until done: () -> Bool = { false }) {
    let end = Date(timeIntervalSinceNow: seconds)
    while !done(), Date() < end { RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.01)) }
  }
  @MainActor func expect(_ answers: [String], at offset: CGFloat? = nil, line: UInt = #line) {
    run { revealAnswers.count >= answers.count }
    // Nothing more may follow.
    run(0.4)
    let place = scroll.contentView.scrollPosition.y
    precondition(
      revealAnswers == answers && (offset ?? place) == place,
      "\(revealAnswers) at \(place), expected \(answers)", line: line)
    revealAnswers = []
  }
  follow(1, 12, instant)
  precondition(revealAnswers.isEmpty, "an answer may not run inside the batch")
  expect(["1 arrived"], at: 250)
  follow(2, 12, smooth)
  expect(["2 unchanged"], at: 250)
  // The engine sends the ticket alone when it finds no target.
  var missing = MacReveal()
  missing.apply(host, 3, 101)
  expect(["3 removed"], at: 250)
  // The answer waits until the engine takes it.
  sceneMoved = true
  follow(14, 12, instant)
  run(0.2)
  precondition(revealAnswers.isEmpty)
  sceneMoved = false
  expect(["14 unchanged"], at: 250)
  // An offset into a row is placed at once.
  follow(15, 12, Float(5).bitPattern ^ Float.infinity.bitPattern)
  expect(["15 arrived"], at: 255)
  // Scroll node 24 has no view of its own, so its row cannot be shown.
  (host.snapshot!.parents[25], host.snapshot!.parents[24]) = (24, 3)
  follow(16, 25, instant)
  expect(["16 removed"])

  // Nothing behind a dialog or a sheet can be revealed.
  scroll.revealPosition(.zero)
  host.snapshot!.groupInert = true
  follow(9, 12, smooth)
  host.snapshot!.groupInert = false
  expect(["9 removed"], at: 0)
  // Neither can what has no box, or stands in something that has none.
  for (ticket, hidden) in [(UInt32(17), UInt32(12)), (18, 26)] {
    host.snapshot!.parents[12] = 26
    host.snapshot!.parents[26] = 3
    host.snapshot!.hidden = hidden
    follow(ticket, 12, instant)
    expect(["\(ticket) removed"], at: 0)
  }
  (host.snapshot!.hidden, host.snapshot!.parents[12]) = (nil, 3)
  let sheet = NSWindow()
  host.testWindow = sheet
  follow(10, 12, instant)
  host.testWindow = window
  expect(["10 removed"], at: 0)

  // AppKit does not advance animations while the display sleeps.
  if CGDisplayIsAsleep(CGMainDisplayID()) != 0 {
    print("The display is asleep: no smooth reveal was followed.")
  } else if !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
    /// Start an animation from the beginning and wait until it is under way.
    @MainActor func glide(_ ticket: UInt32) {
      scroll.revealPosition(.zero)
      follow(ticket, 12, smooth)
      precondition(scroll.contentView.scrollPosition.y < 50, "the smooth reveal jumped")
      run { scroll.contentView.scrollPosition.y > 50 }
      precondition(scroll.contentView.scrollPosition.y > 50, "the smooth reveal did not start")
    }
    glide(4)
    expect(["4 arrived"], at: 250)
    glide(5)
    scroll.isLiveScrolling = true
    expect(["5 interrupted"])
    scroll.isLiveScrolling = false
    glide(6)
    follow(7, 13, instant)
    expect(["6 superseded", "7 arrived"])
    glide(8)
    host.snapshot?.generation += 1
    expect(["8 removed"])
    // The target or something around it can lose its box on the way.
    for (ticket, hidden) in [(UInt32(19), UInt32(12)), (20, 26)] {
      host.snapshot!.parents[12] = 26
      glide(ticket)
      host.snapshot!.hidden = hidden
      expect(["\(ticket) removed"])
      host.snapshot!.hidden = nil
    }
    host.snapshot!.parents[12] = 3
    // A reveal that moves nothing takes nothing over, and a sheet does not stop one under way.
    glide(11)
    host.testWindow = sheet
    follow(12, 13, instant)
    run { revealAnswers.count == 2 }
    precondition(scroll.contentView.scrollPosition.y > 249, "an answer before the end")
    expect(["12 removed", "11 arrived"], at: 250)
    host.testWindow = window
  }
}

// AppKit moves the clip through the gesture and its momentum. Replay those movements
// at the boundary where RecordingScrollView receives the routed events.
MainActor.assumeIsolated {
  let window = NSWindow(
    contentRect: NSMakeRect(0, 0, 320, 200), styleMask: [.borderless], backing: .buffered,
    defer: false)
  let host = SessionView()
  host.testWindow = window
  let page = SceneScrollView(nodeId: 3, frame: window.contentView!.bounds)
  window.contentView!.addSubview(page)
  page.updateExtent(NSMakeSize(320, 600))
  host.views[3] = page
  let list = SceneScrollView(nodeId: 8, frame: NSMakeRect(0, 80, 320, 200))
  page.flippedDoc.addSubview(list)
  host.snapshot!.frames[8] = list.frame
  host.snapshot!.parents[8] = 3
  list.host = host
  host.views[8] = list
  host.snapshot!.parents[11] = 8
  let clip = list.contentView
  @MainActor func append(_ rows: Int) {
    host.rowCount += rows
    let height = CGFloat(host.rowCount) * 40
    host.snapshot!.frames[11] = NSMakeRect(0, height - 40, 320, 40)
    list.updateExtent(NSMakeSize(320, height))
  }
  @MainActor func wheel(
    _ phase: CGScrollPhase?, _ delta: Int32, momentum: CGMomentumScrollPhase = .none
  ) {
    let raw = CGEvent(
      scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1,
      wheel1: delta, wheel2: 0, wheel3: 0)!
    raw.setIntegerValueField(.scrollWheelEventScrollPhase, value: Int64(phase?.rawValue ?? 0))
    raw.setIntegerValueField(.scrollWheelEventMomentumPhase, value: Int64(momentum.rawValue))
    list.scrollWheel(with: NSEvent(cgEvent: raw)!)
    let event = list.wheels.removeFirst()
    let center = NotificationCenter.default
    if event.phase == .began {
      center.post(name: NSScrollView.willStartLiveScrollNotification, object: list)
    }
    if event.scrollingDeltaY != 0 {
      clip.scroll(to: NSMakePoint(0, clip.bounds.minY - event.scrollingDeltaY))
      center.post(name: NSScrollView.didLiveScrollNotification, object: list)
    }
    if event.momentumPhase == .ended {
      center.post(name: NSScrollView.didEndLiveScrollNotification, object: list)
    }
  }
  var reveal = MacReveal()
  let smoothEnd: UInt32 = 32 + 14
  append(25)
  list.revealPosition(NSMakePoint(0, 800))
  wheel(.began, 20)
  wheel(.changed, 60)
  append(1)
  reveal.apply(host, 21, 100)
  reveal.apply(host, 11, smoothEnd)
  precondition(
    clip.bounds.minY == 720 && clip.animator().bounds.minY == 720,
    "an append pulled the reader from 720 to \(clip.bounds.minY), aiming at \(clip.animator().bounds.minY)"
  )
  precondition(page.contentView.animator().bounds.minY == 0, "a reveal escaped to the page")
  RevealResults.current(host)?.advance()
  precondition(revealAnswers == ["21 interrupted"])
  revealAnswers = []
  wheel(.ended, 0)
  wheel(nil, 40, momentum: .begin)
  append(4)
  reveal.apply(host, 11, smoothEnd)
  precondition(clip.bounds.minY == 680, "a distant end took over momentum at \(clip.bounds.minY)")
  wheel(nil, 0, momentum: .end)
  precondition(!list.isLiveScrolling && clip.bounds.minY == 680 && host.changes.last == 680)
  reveal.apply(host, 11, smoothEnd)
  precondition(clip.bounds.minY == 1000, "an idle reveal lost the new end")

  // A marker above a footer and an instant jump remain directed scrolls.
  host.snapshot!.parents[12] = 8
  host.snapshot!.frames[12] = NSMakeRect(0, 1120, 320, 40)
  wheel(.began, 400)
  reveal.apply(host, 12, smoothEnd)
  precondition(clip.bounds.minY == 960)
  reveal.apply(host, 11, 16 + 14)
  precondition(clip.bounds.minY == 1000)
  wheel(.ended, 0)
  wheel(nil, 0, momentum: .end)
}
