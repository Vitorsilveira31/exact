import UIKit

@MainActor final class GestureTimingChecks {
  init(_ host: SessionView) {
    DispatchQueue.main.async { self.exercise(host) }
  }

  private func exercise(_ host: SessionView) {
    func view(_ name: String) -> UIView {
      host.views.values.first { $0.accessibilityIdentifier == name }!
    }
    let photo = view("photo")
    let card = view("card")
    let button = view("move") as! UIControl
    func move(to target: Float, then sample: @escaping () -> Void) {
      button.sendActions(for: .touchUpInside)
      func afterRevision() {
        let row: ExactSceneTransform? = host.snapshot?.row(UInt32(photo.tag), .transform)
        if row?.tx == target {
          sample()
        } else {
          DispatchQueue.main.asyncAfter(deadline: .now() + 0.01, execute: afterRevision)
        }
      }
      DispatchQueue.main.async(execute: afterRevision)
    }

    // A layer animation can hide a correct gesture sample until the animation ends.
    func competing() -> Bool {
      photo.layer.animation(forKey: "exact.transform.translation.x") != nil
    }
    let mounted = photo.transform.tx
    let onMount = competing()
    move(to: 150) {
      let immediate = card.transform.tx
      let onEdit = competing()
      let fading = photo.layer.animation(forKey: "exact.opacity") != nil
      GestureSessionHost.forHost(host).display(at: CACurrentMediaTime() + 5)
      let midpoint = photo.transform.tx
      move(to: 50) {
        let samples: [String: Any] = [
          "swipe": self.replaceSwipe(view("swipe"), in: host),
          "mounted": mounted, "competing": onMount || onEdit, "fade": fading,
          "card": immediate, "midpoint": midpoint, "stopped": photo.transform.tx,
        ]
        let url = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
          .appendingPathComponent("timing.json")
        try! JSONSerialization.data(withJSONObject: samples).write(to: url, options: .atomic)
      }
    }
  }

  private func replaceSwipe(_ card: UIView, in host: SessionView) -> [CGFloat] {
    let session = GestureSessionHost.forHost(host)
    var node = UInt64(card.tag)
    let row: ExactSceneGesture = host.snapshot!.row(UInt32(node), .gesture)!
    var time = CACurrentMediaTime() + 6
    func drag(_ distance: Double) -> CGFloat {
      for (phase, x) in [(0, 0.0), (1, 12.0), (1, 12 + distance), (2, 12 + distance)] {
        time += 0.2
        _ = exact_gesture_step_pointer(
          session.raw, 1, UInt32(phase), x, 0, time, .infinity, .infinity, &node, 1)
      }
      time += 3
      session.display(at: time)
      return card.transform.tx
    }
    let left = drag(100)
    ExactGestureBridge.sync(card, in: host, row: row, dsl: "swipe(both, commit=120)")
    time += 3
    session.display(at: time)
    return [left, card.transform.tx, drag(-90), drag(100)]
  }
}
