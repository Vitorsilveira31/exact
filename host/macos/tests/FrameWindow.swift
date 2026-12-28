extension MacWakeHost {
  var activeTimer: DispatchSourceTimer? { timer }
}

// Shadows Darwin's clock, so that a sleep is a jump of it against Dispatch's.
nonisolated(unsafe) var slept: UInt64 = 0
func clock_gettime_nsec_np(_ id: clockid_t) -> UInt64 {
  DispatchTime.now().uptimeNanoseconds + (id == CLOCK_MONOTONIC_RAW ? slept : 0)
}

// A timer does not report its leeway, so this shadows the method of Dispatch that sets it.
nonisolated(unsafe) var leeways: [DispatchTimeInterval] = []
extension DispatchSourceTimer {
  func schedule(
    deadline: DispatchTime, repeating interval: DispatchTimeInterval, leeway: DispatchTimeInterval
  ) {
    leeways.append(leeway)
    schedule(deadline: deadline, repeating: Double.infinity, leeway: leeway)
  }
}

// Hold callbacks across invalidation so a stale delivery is deterministic.
final class CADisplayLink: NSObject {
  let target: NSObject
  let selector: Selector
  var invalidated = false

  init(_ target: NSObject, _ selector: Selector) {
    self.target = target
    self.selector = selector
  }

  func add(to loop: RunLoop, forMode mode: RunLoop.Mode) {
    precondition(loop === RunLoop.main && mode == .common)
  }

  func invalidate() { invalidated = true }
  func deliver() { _ = target.perform(selector, with: self) }
}

// Shadows AppKit's property, so any Mac runs this test as a 120 Hz screen.
extension NSScreen {
  var maximumFramesPerSecond: Int { 120 }
}

final class FrameWindow: NSWindow {
  var shown = true
  override var occlusionState: NSWindow.OcclusionState { shown ? [.visible] : [] }
  func show(_ next: Bool) {
    shown = next
    NotificationCenter.default.post(
      name: NSWindow.didChangeOcclusionStateNotification, object: self)
  }
}

final class SessionView {
  let clock: MacWakeHost
  var leeway = 0.0
  init(framePaced: Bool = true) { clock = MacWakeHost(framePaced: framePaced) }
  private var attached: NSWindow?
  var windowReads = 0
  var window: NSWindow? {
    get {
      windowReads += 1
      return attached
    }
    set { attached = newValue }
  }
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
  var links: [CADisplayLink] = []
  var next: Double? = 0
  var draining = true
  var acceptsWake = true
  var arms = 0
  var wakes = 0
  var onWake: (SessionView) -> Void = { _ in }
  var takes = 0
  var intervals: [Double] = []

  func displayLink(target: NSObject, selector: Selector) -> CADisplayLink {
    let link = CADisplayLink(target, selector)
    links.append(link)
    return link
  }

  func take() {
    takes += 1
    if draining { clock.rearm(self) }
  }
}

func queryAppDeadline(
  _ raw: UnsafeMutableRawPointer, _ now: Double, _ at: inout Double, _ leeway: inout Double,
  _ token: inout OpaquePointer?
) -> Bool {
  let host = Unmanaged<SessionView>.fromOpaque(raw).takeUnretainedValue()
  guard host.draining, let next = host.next else { return false }
  at = next
  leeway = host.leeway
  host.arms += 1
  token = OpaquePointer(raw)
  return true
}

func presentAppFrames(_ raw: UnsafeMutableRawPointer, _ interval: Double) -> Bool {
  Unmanaged<SessionView>.fromOpaque(raw).takeUnretainedValue().intervals.append(interval)
  return true
}

func sameAppDeadlineArm(_ a: OpaquePointer?, _ b: OpaquePointer?) -> Bool { a == b }

func releaseAppDeadlineArm(_ token: OpaquePointer) {
  let host = Unmanaged<SessionView>.fromOpaque(UnsafeRawPointer(token)).takeUnretainedValue()
  host.arms -= 1
  precondition(host.arms >= 0)
}

func postAppWake(_ raw: UnsafeMutableRawPointer, _ token: OpaquePointer?, _ now: Double) -> Bool {
  let host = Unmanaged<SessionView>.fromOpaque(raw).takeUnretainedValue()
  precondition(host.arms == 1 && token == OpaquePointer(raw) && now >= host.next!)
  guard host.acceptsWake else { return false }
  host.wakes += 1
  host.onWake(host)
  return true
}

MainActor.assumeIsolated {
  _ = NSApplication.shared
  let window = FrameWindow(
    contentRect: NSMakeRect(0, 0, 100, 100), styleMask: [], backing: .buffered, defer: false)
  let host = SessionView()
  host.window = window
  host.take()
  host.take()
  precondition(host.links.count == 1 && host.arms == 1)
  // A Mac without a screen presents no frames.
  let frame = window.screen == nil ? [] : [1000.0 / 120]
  precondition(host.intervals == frame, "one report of the screen's frame")
  let old = host.links[0]
  window.show(false)
  precondition(old.invalidated && host.arms == 1)
  window.show(true)
  precondition(host.links.count == 2)
  precondition(
    host.intervals.dropFirst(frame.count) == (frame.isEmpty ? [] : [0] + frame),
    "a hidden window has no frames")
  let current = host.links[1]
  old.deliver()
  precondition(!current.invalidated && host.wakes == 0, "Old callback stopped the new display link")

  let beforeFrames = host.takes
  host.acceptsWake = false
  current.deliver()
  precondition(host.wakes == 0 && host.arms == 1 && host.takes == beforeFrames)
  host.acceptsWake = true
  for count in 1...4 {
    current.deliver()
    precondition(host.wakes == count && host.arms == 1)
    precondition(host.takes == beforeFrames + (macCoreOffMain ? 0 : count))
    precondition(!current.invalidated && host.links.count == 2, "Rebuilt the link between frames")
  }
  host.next = macHostNowMs() + 30_000
  host.take()
  precondition(current.invalidated && host.arms == 1)
  let timer = host.clock.activeTimer!
  host.next = macHostNowMs() + 60_000
  host.take()
  precondition(host.clock.activeTimer === timer && host.arms == 1, "Rebuilt an armed timer")
  host.next = 0
  host.take()
  precondition(timer.isCancelled && host.clock.activeTimer == nil)
  precondition(host.links.count == 3)
  let previous = host.links[2]
  host.window = FrameWindow(
    contentRect: window.frame, styleMask: [], backing: .buffered, defer: false)
  host.take()
  precondition(previous.invalidated && host.links.count == 4)
  let moved = host.links[3]
  previous.deliver()
  precondition(!moved.invalidated && host.wakes == 4)
  host.draining = false
  moved.deliver()
  precondition(moved.invalidated && host.arms == 0 && host.wakes == 5)

  host.draining = true
  host.take()
  let last = host.links.last!
  precondition(!last.invalidated && host.arms == 1)
  host.next = nil
  host.take()
  last.deliver()
  precondition(last.invalidated && host.arms == 0 && host.wakes == 5)

  host.window = nil
  host.next = macHostNowMs() + 30_000
  host.take()
  let pending = host.clock.activeTimer!
  host.next = 0
  host.take()
  let beforeTimer = host.takes
  host.draining = false
  let deadline = Date().addingTimeInterval(5)
  while host.wakes == 5 && Date() < deadline {
    _ = RunLoop.main.run(mode: .default, before: deadline)
  }
  precondition(host.wakes == 6 && host.arms == 0)
  precondition(host.takes == beforeTimer + (macCoreOffMain ? 0 : 1))
  if macCoreOffMain {
    // The accepted arm is hidden until the worker publishes the next one.
    precondition(host.clock.activeTimer === pending && !pending.isCancelled)
    host.draining = true
    host.next = macHostNowMs() + 30_000
    host.take()
    precondition(host.clock.activeTimer === pending && host.arms == 1)
    host.next = nil
    host.take()
    precondition(host.arms == 0)
  }
  precondition(pending.isCancelled && host.clock.activeTimer == nil)

  for paced in [true, false] {
    let timerHost = SessionView(framePaced: paced)
    timerHost.window = window
    timerHost.next = macHostNowMs() + 60_000
    timerHost.leeway = 6_000
    window.show(true)
    leeways = []
    timerHost.take()
    let clock = timerHost.clock
    let source = clock.activeTimer!
    precondition(leeways == [.milliseconds(500)], "visible minute timer")
    window.show(false)
    window.show(true)
    precondition(leeways.dropFirst() == [.seconds(6), .milliseconds(500)])
    timerHost.leeway = 100
    window.show(false)
    window.show(true)
    precondition(leeways.dropFirst(3) == [.milliseconds(100), .milliseconds(100)])
    precondition(clock.activeTimer === source && timerHost.arms == 1 && timerHost.wakes == 0)
    if macCoreOffMain && !paced {
      timerHost.next = 0
      timerHost.take()
      timerHost.draining = false
      let deadline = Date().addingTimeInterval(5)
      while timerHost.wakes == 0 && Date() < deadline {
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
      window.show(false)
      window.show(true)
      precondition(timerHost.wakes == 1 && clock.activeTimer === source && !source.isCancelled)
      timerHost.draining = true
    }
    precondition(paced || timerHost.intervals.isEmpty, "an interval timer asked for frames")
    timerHost.next = nil
    timerHost.take()
    precondition(source.isCancelled && timerHost.arms == 0)
    let reads = timerHost.windowReads
    timerHost.take()
    precondition(timerHost.windowReads == reads, "a turn without a deadline looks at the window")
  }

  let sleeper = SessionView(framePaced: false)
  // The Mac slept before the launch too.
  slept = 3_600_000_000_000
  sleeper.next = macHostNowMs() + 60_000
  sleeper.take()
  func wakeMac() {
    NSWorkspace.shared.notificationCenter.post(
      name: NSWorkspace.didWakeNotification, object: nil)
    _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.2))
  }
  slept += 30_000_000_000
  wakeMac()
  precondition(sleeper.wakes == 0 && sleeper.arms == 1, "half of the wait is left")
  slept += 600_000_000_000
  let end = Date().addingTimeInterval(5)
  sleeper.onWake = { $0.next = macHostNowMs() + 60_000 }
  while sleeper.wakes == 0 && Date() < end { wakeMac() }
  precondition(sleeper.wakes == 1, "a timer that came due asleep fires once, on waking")
}
