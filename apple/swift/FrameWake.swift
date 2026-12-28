import UIKit

/// Wakes frame timers with the screen's frames (LLP 1258.003 D3). The link runs while one is
/// armed, and pauses in the first frame that finds none.
final class FrameWake {
  private var link: CADisplayLink?
  private var frameMs = 0.0
  private var lent: UnsafeMutableRawPointer?
  private weak var host: SessionView?
  private var arm: WakeArm?
  private var settle: (() -> Void)?

  deinit { link?.invalidate() }

  /// Tell the engine how long one frame of the screen that shows `host` is.
  func present(_ host: SessionView, _ session: UnsafeMutableRawPointer) {
    guard let rate = host.window?.screen.maximumFramesPerSecond, rate > 0 else { return }
    let interval = 1000 / Double(rate)
    guard interval != frameMs || lent != session else { return }
    guard exact_session_present_frames(session, interval) else { return }
    (frameMs, lent) = (interval, session)
    link?.preferredFrameRateRange = range
  }

  /// The revision just applied waits for `settle`. The run loop calls it before it sleeps, and a
  /// run loop whose turns fill the frame does not sleep. The next frame calls it then: a turn that
  /// runs before it cannot show its result.
  func applied(_ settle: @escaping () -> Void) {
    if arm != nil { self.settle = settle }
  }

  /// Take a frame timer's wake, whose leeway is one frame. Any other wake keeps its timer.
  func wakes(_ host: SessionView, _ next: WakeArm, leeway: Double) -> Bool {
    arm = leeway == frameMs ? next : nil
    guard arm != nil else { return false }
    self.host = host
    if link == nil {
      let link = CADisplayLink(
        target: FrameWakeTarget(self), selector: #selector(FrameWakeTarget.step(_:)))
      link.preferredFrameRateRange = range
      link.add(to: .main, forMode: .common)
      self.link = link
    }
    link?.isPaused = false
    return true
  }

  // An iPhone presents above 60 Hz only for a link that asks for it.
  private var range: CAFrameRateRange {
    let rate = Float(1000 / frameMs)
    return CAFrameRateRange(minimum: min(60, rate), maximum: rate, preferred: rate)
  }

  fileprivate func step(_ link: CADisplayLink) {
    guard let arm, let host, host.wake.arm === arm else {
      link.isPaused = true
      return
    }
    let now = hostNow()
    guard now >= arm.due else { return }
    let settle = settle
    self.settle = nil
    settle?()
    host.wake.fire(host, arm, now: now)
  }
}

/// A display link keeps its target, so the target does not keep the wake.
private final class FrameWakeTarget: NSObject {
  private weak var wake: FrameWake?
  init(_ wake: FrameWake) { self.wake = wake }
  @objc func step(_ link: CADisplayLink) { wake?.step(link) }
}
