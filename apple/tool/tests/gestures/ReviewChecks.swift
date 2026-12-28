import UIKit

@MainActor final class ReviewChecks {
  init(_ host: SessionView) {
    DispatchQueue.main.async { self.drag(in: host) }
  }

  private func drag(in host: SessionView) {
    guard
      let bridge = host.views.values.flatMap({ $0.gestureRecognizers ?? [] })
        .compactMap({ $0 as? ExactGestureBridge }).first,
      let card = bridge.view,
      let row: ExactSceneGesture = host.snapshot?.row(UInt32(bridge.nodeId), .gesture)
    else { preconditionFailure("Missing review card") }
    let session = GestureSessionHost.forHost(host)
    let raw = session.raw!
    var node = bridge.nodeId
    var time = CACurrentMediaTime()
    func step(_ phase: UInt32, _ x: Double) {
      time += 0.01
      _ = exact_gesture_step_pointer(raw, 1, phase, x, 0, time, .infinity, .infinity, &node, 1)
      session.display(at: time)
    }
    step(0, 0)
    step(1, 5)
    step(1, 95)
    let held = card.transform.tx
    precondition(held > 64)
    for choice in ["none", "both"] {
      ExactGestureBridge.sync(
        card, in: host, row: row, dsl: "swipe(both, knee=64, haptic=\(choice))")
      precondition(bridge.view === card && card.transform.tx == held, "Swipe detached")
      step(1, 95)
      precondition(card.transform.tx == held, "Swipe moved")
    }
    step(2, 95)
    var cues = [UInt32](repeating: 0, count: 3)
    let count = exact_gesture_take_haptics(raw, &cues, 3)
    precondition(count == 1 && cues[0] == 1, "Expected one light cue")
    session.drainCommits()
  }
}
