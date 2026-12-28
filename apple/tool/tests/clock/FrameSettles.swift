import UIKit

/// The screen's link, stepped by the test.
class CADisplayLink: NSObject {
  var preferredFrameRateRange = CAFrameRateRange()
  var isPaused = false
  private let target: NSObject, selector: Selector
  init(target: NSObject, selector: Selector) {
    (self.target, self.selector) = (target, selector)
    super.init()
  }
  func add(to: RunLoop, forMode: RunLoop.Mode) {}
  func invalidate() {}
  func frame() { target.perform(selector, with: self) }
}
struct Screen { let maximumFramesPerSecond = 120 }
struct Window { let screen = Screen() }
final class WakeArm {
  let due: Double
  init(_ due: Double) { self.due = due }
}
final class Wake {
  var arm: WakeArm?
  func fire(_ host: SessionView, _ arm: WakeArm, now: Double) { host.log.append("turn") }
}
final class SessionView {
  let window: Window? = Window()
  let wake = Wake()
  var log: [String] = []
}
func hostNow() -> Double { 100 }
func exact_session_present_frames(_: UnsafeMutableRawPointer, _: Double) -> Bool { true }

@main
struct FrameSettles {
  static func main() {
    let (host, frames) = (SessionView(), FrameWake())
    frames.present(host, UnsafeMutableRawPointer(bitPattern: 8)!)
    func arm(_ due: Double) {
      let arm = WakeArm(due)
      host.wake.arm = arm
      guard frames.wakes(host, arm, leeway: 1000 / 120) else { exit(2) }
    }
    func frame() -> [String] {
      host.log = []
      let link = Mirror(reflecting: frames).children.lazy.compactMap { $0.value as? CADisplayLink }
      link.first!.frame()
      return host.log
    }
    arm(100)
    frames.applied { host.log.append("settle") }
    guard frame() == ["settle", "turn"] else { exit(3) }
    guard frame() == ["turn"] else { exit(4) }
    // A frame that runs no turn leaves the revision to the run loop.
    frames.applied { host.log.append("settle") }
    arm(200)
    guard frame() == [] else { exit(5) }
    arm(100)
    guard frame() == ["settle", "turn"] else { exit(6) }
  }
}
