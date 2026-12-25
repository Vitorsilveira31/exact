import UIKit

func linksSliderText() -> Bool { true }

final class Snapshot {
  var item = ExactSceneNode()
  var form = ExactSceneFormControl(node: 7, flags: 4, value: 10, min: 5, max: 32, step: 5)
  var valueText = ""
  func node(_ id: UInt32) -> ExactSceneNode? { id == 7 ? item : nil }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? { form as? T }
  func name(_ id: UInt32) -> String { "New cards per day" }
  func text(_ id: UInt32) -> String { valueText }
  func inert(_ id: UInt32) -> Bool { false }
  func nativeTarget(_ id: UInt32) -> ExactSceneTarget? {
    ExactSceneTarget(revision: 1, node: id, generation: item.generation)
  }
}

final class SessionView: UIView {
  var views: [UInt32: UIView] = [:]
  var snapshot: Snapshot?
  var sent: [String] = []
  var answers: [(Bool) -> Void] = []
  func postNativeInput(_ target: ExactSceneTarget, _ kind: SceneNativeEvent, value: String) -> Bool
  {
    sent.append("\(kind == .controlinput ? "input" : "change") \(value)")
    return true
  }
  func runPosted(shown: Bool, activation: Bool, completion: @escaping (Bool) -> Void) {
    precondition(activation)
    answers.append(completion)
  }
}

@main
struct Probe {
  @MainActor static func main() {
    let host = SessionView()
    let scene = Snapshot()
    scene.item.node = 7
    scene.item.generation = 1
    let stepper = SceneStepper()
    host.views[7] = stepper
    host.snapshot = scene
    func expect(_ value: Double, _ sent: [String], _ step: String) {
      guard stepper.value == value, host.sent == sent else {
        print("\(step): \(stepper.value) \(host.sent), expected \(value) \(sent)")
        exit(42)
      }
      host.sent = []
    }
    /// A standalone probe has no UIApplication to route sendActions.
    func press(_ value: Double) {
      stepper.value = value
      let action = stepper.actions(forTarget: stepper, forControlEvent: .valueChanged)![0]
      _ = stepper.perform(Selector(action))
    }
    func answer(_ count: Int) {
      for _ in 0..<count { host.answers.removeFirst()(true) }
    }
    host.syncStepperFace(7)
    expect(10, [], "mounted")
    guard stepper.minimumValue == 5, stepper.maximumValue == 30, stepper.stepValue == 5 else {
      print("range \(stepper.minimumValue) to \(stepper.maximumValue) by \(stepper.stepValue)")
      exit(43)
    }
    precondition(stepper.isAccessibilityElement && stepper.accessibilityTraits == .adjustable)
    precondition(stepper.accessibilityLabel == "New cards per day")
    precondition(stepper.accessibilityValue == "10")

    // Hold the button: the second step leaves before the scene shows the first.
    press(15)
    press(20)
    scene.form.value = 15
    scene.valueText = "15 cards"
    host.syncStepperFace(7)
    answer(2)
    expect(20, ["input 15.0", "change 15.0", "input 20.0", "change 20.0"], "held")
    precondition(stepper.accessibilityValue == "20")
    scene.form.value = 20
    scene.valueText = "20 cards"
    host.syncStepperFace(7)
    answer(2)
    expect(20, [], "answered")
    precondition(stepper.accessibilityValue == "20 cards")

    // The app keeps 20.
    press(25)
    answer(2)
    expect(20, ["input 25.0", "change 25.0"], "refused")

    scene.form.value = 25
    host.syncStepperFace(7)
    stepper.accessibilityIncrement()
    answer(2)
    stepper.accessibilityIncrement()
    stepper.accessibilityIncrement()
    expect(
      30, Array(repeating: ["input 30.0", "change 30.0"], count: 2).flatMap { $0 }, "adjusted")

    // Another element reuses the view, then the old answers come.
    scene.item.generation = 2
    scene.form = ExactSceneFormControl(node: 7, flags: 4, value: 0.3, min: 0, max: 1, step: 0.1)
    scene.valueText = ""
    host.syncStepperFace(7)
    precondition(abs(stepper.maximumValue - 1) < 1e-6 && stepper.accessibilityValue == "0.3")
    stepper.accessibilityDecrement()
    answer(2)
    expect(stepper.value, ["input 0.2", "change 0.2"], "reused")
    precondition(abs(stepper.value - 0.2) < 1e-6)
    answer(2)

    // UIKit throws for a range of one value.
    scene.form = ExactSceneFormControl(node: 7, flags: 4, value: 3, min: 3, max: 3, step: 1)
    host.syncStepperFace(7)
    precondition(!stepper.isEnabled && stepper.accessibilityTraits.contains(.notEnabled))
    stepper.accessibilityIncrement()
    expect(3, [], "disabled")
  }
}
