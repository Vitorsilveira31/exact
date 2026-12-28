import UIKit

// Shadows Darwin's clock, so that a sleep is a jump of it against Dispatch's. The device also
// slept for an hour before the launch.
nonisolated(unsafe) var slept: UInt64 = 3_600_000_000_000
func clock_gettime_nsec_np(_ id: clockid_t) -> UInt64 {
  DispatchTime.now().uptimeNanoseconds + (id == CLOCK_MONOTONIC_RAW ? slept : 0)
}

final class SessionView {
  let session: UnsafeMutableRawPointer? = UnsafeMutableRawPointer(bitPattern: 8)
  let wake = Wake()
  func refuse(_ error: String) { exit(9) }
  func sessionError() -> String { "" }
  func take() { wake.rearm(self) }
}
nonisolated(unsafe) var due = 0.0
nonisolated(unsafe) var fired: [Double] = []

func fire(_ now: Double) {
  guard now >= due else { return }
  fired.append(now)
  due = now + 60_000
}
extension Wake {
  func recordInstalledWake(_: SessionView, _: @escaping () -> Void) {}
  func keepsCanvasClockOwnership() -> Bool { false }
}
#if CAPTURED_CLOCK
  struct FrameWake {
    func present(_: SessionView, _: UnsafeMutableRawPointer) {}
    func applied(_: () -> Void) {}
    func wakes(_: SessionView, _: WakeArm, leeway: Double) -> Bool { false }
  }
  extension Wake {
    func interceptWake(_: SessionView, next: WakeArm) -> Bool { false }
    func allowsRetiredWakeDrain() -> Bool { false }
    func clearInstalledWake() {}
  }
  func exact_armed_deadline_release(_: OpaquePointer) {}
  func exact_armed_deadline_same(_: OpaquePointer, _: OpaquePointer) -> Bool { true }
  func exact_session_deadline(
    _: UnsafeMutableRawPointer, _ now: Double, _ at: inout Double, _ leeway: inout Double,
    _ arm: inout OpaquePointer?
  ) -> Bool {
    (at, arm) = (due, OpaquePointer(bitPattern: 8))
    return true
  }
  func exact_session_wake(
    _: UnsafeMutableRawPointer, _: OpaquePointer, _ now: Double, _ ran: inout Bool
  ) -> Bool {
    let before = fired.count
    fire(now)
    ran = fired.count > before
    return true
  }
#else
  extension Wake {
    func allowsUnscopedCanvasWake() -> Bool { false }
  }
  func exact_session_deadline(
    _: UnsafeMutableRawPointer, _ now: Double, _ at: inout Double, _ leeway: inout Double
  ) -> Bool {
    at = due
    return true
  }
  func exact_session_wake(_: UnsafeMutableRawPointer, _ now: Double) -> Bool {
    fire(now)
    return true
  }
#endif

@main
struct SleepWake {
  @MainActor static func main() {
    let host = SessionView()
    host.wake.live = true
    due = hostNow() + 100
    host.take()
    func wait(_ limit: Double, until done: () -> Bool) {
      let end = Date().addingTimeInterval(limit)
      while !done() && Date() < end {
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    // Time asleep before the launch does not move a wait.
    wait(5) { fired.count == 1 }
    guard fired.count == 1 else { exit(1) }
    func sleep(_ seconds: UInt64) {
      slept += seconds * 1_000_000_000
      NotificationCenter.default.post(name: UIScene.willEnterForegroundNotification, object: nil)
    }
    sleep(30)
    wait(0.3) { fired.count > 1 }
    guard fired.count == 1 else { exit(2) }
    // Ten minutes asleep miss many beats, and the timer fires once.
    sleep(600)
    wait(5) { fired.count > 1 }
    guard fired.count == 2, fired[1] - fired[0] >= 630_000 else { exit(3) }
    wait(0.3) { fired.count > 2 }
    guard fired.count == 2 else { exit(4) }
  }
}
