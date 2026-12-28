import UIKit

// One timer posts the clock reading for the engine's deadline (LLP 1172.005 E1).
// The leeway is the declared tolerance or a tenth of the wait.
/// The session's clock. It counts the time that the device sleeps; a timer's clock does not.
func hostNow() -> Double { Double(clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW)) / 1_000_000 }
private func clampedUptimeNanoseconds(_ ms: Double) -> UInt64 {
  guard ms.isFinite, ms > 0 else { return ms.isInfinite && ms > 0 ? UInt64.max : 0 }
  let ns = (ms * 1_000_000).rounded(.up)
  guard ns.isFinite, ns < Double(UInt64.max) else { return UInt64.max }
  return UInt64(ns)
}
private func clampedLeewayMicroseconds(_ ms: Double) -> Int {
  guard ms.isFinite, ms > 0 else { return 0 }
  let us = (ms * 1000).rounded(.up)
  guard us.isFinite, us < Double(Int.max) else { return Int.max }
  return Int(us)
}
#if CAPTURED_CLOCK
  final class WakeArm {
    let raw: OpaquePointer
    let due: Double
    init(_ raw: OpaquePointer, _ due: Double) {
      self.raw = raw
      self.due = due
    }
    deinit { exact_armed_deadline_release(raw) }
  }
#endif
final class Wake {
  private(set) var timer: DispatchSourceTimer?
  private(set) var wakes = 0
  /// Whether the session clock is the device's. The development host's seek clock never is.
  var live = false
  private weak var host: SessionView?
  init() {
    NotificationCenter.default.addObserver(
      self, selector: #selector(returned), name: UIScene.willEnterForegroundNotification,
      object: nil)
  }
  /// An armed timer did not count the time asleep.
  @objc private func returned() {
    guard armedAt != nil, let host else { return }
    cancel()
    rearm(host)
  }
  func rearm(_ host: SessionView) {
    guard live, let session = host.session else { return cancel() }
    var at = 0.0
    var leeway = 0.0
    #if CAPTURED_CLOCK
      frames.present(host, session)
      var raw: OpaquePointer?
      guard exact_session_deadline(session, hostNow(), &at, &leeway, &raw), let raw else {
        return cancel()
      }
      let next = WakeArm(raw, at)
      if let arm, arm.due == at, exact_armed_deadline_same(arm.raw, next.raw) { return }
      cancel()
      if frames.wakes(host, next, leeway: leeway) {
        arm = next
        return
      }
      let source = DispatchSource.makeTimerSource(queue: .main)
      let handler = { [weak self, weak host] in
        guard let self, let host else { return }
        if self.interceptWake(host, next: next) { return }
        self.fire(host, next, now: hostNow())
      }
      source.setEventHandler(handler: handler)
      recordInstalledWake(host, handler)
      arm = next
      timer = source
    #else
      guard exact_session_deadline(session, hostNow(), &at, &leeway) else {
        return cancel()
      }
      guard at != armedAt else { return }
      cancel()
      let source = DispatchSource.makeTimerSource(queue: .main)
      let handler = { [weak self, weak host, weak source] in
        guard let self, let host else { return }
        if self.allowsUnscopedCanvasWake() { return self.fire(host) }
        guard let source, self.timer === source, host.session == session else { return }
        self.fire(host)
      }
      source.setEventHandler(handler: handler)
      recordInstalledWake(host, handler)
      timer = source
      armedAt = at
    #endif
    let slept = hostNow() - Double(DispatchTime.now().uptimeNanoseconds) / 1_000_000
    self.host = host
    source.schedule(
      deadline: DispatchTime(uptimeNanoseconds: clampedUptimeNanoseconds(at - slept)),
      repeating: .never, leeway: .microseconds(clampedLeewayMicroseconds(leeway)))
    source.resume()
  }
  #if CAPTURED_CLOCK
    func applied(_ settle: @escaping () -> Void) { frames.applied(settle) }
    private(set) var arm: WakeArm?
    private let frames = FrameWake()
    #if ACCEPTANCE
      var installedHandler: (() -> Void)?
    #endif
    var armedAt: Double? { arm?.due }
    func fire(_ host: SessionView, _ token: WakeArm, now: Double) {
      let current = arm === token
      guard current || allowsRetiredWakeDrain() else { return }
      guard let session = host.session else { return }
      if current { cancel() }
      var ran = false
      if !exact_session_wake(session, token.raw, now, &ran) {
        host.refuse(host.sessionError())
      }
      if ran {
        wakes += 1
        host.take()
      } else if current {
        rearm(host)
      }
    }
    func cancel() {
      timer?.cancel()
      timer = nil
      arm = nil
      clearInstalledWake()
    }
    func dispose() {
      cancel()
      if keepsCanvasClockOwnership() { return }
      #if CANVAS
        live = false
      #endif
    }
  #else
    private(set) var armedAt: Double?
    private func fire(_ host: SessionView) {
      guard let session = host.session else { return }
      cancel()
      wakes += 1
      if !exact_session_wake(session, hostNow()) { host.refuse(host.sessionError()) }
      host.take()
    }
    func cancel() {
      timer?.cancel()
      timer = nil
      armedAt = nil
    }
    func dispose() {
      if keepsCanvasClockOwnership() { return cancel() }
      cancel()
      live = false
    }
  #endif
}
