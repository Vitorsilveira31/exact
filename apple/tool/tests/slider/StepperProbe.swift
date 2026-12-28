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
  var covered = false
  func inert(_ id: UInt32) -> Bool { covered }
  func nativeTarget(_ id: UInt32) -> ExactSceneTarget? {
    ExactSceneTarget(revision: 1, node: id, generation: item.generation)
  }
}

final class SessionView: UIView {
  var views: [UInt32: UIView] = [:]
  var snapshot: Snapshot?
  var sent: [String] = []
  var answers: [(Bool) -> Void] = []
  var activations: [Bool] = []
  func postNativeInput(_ target: ExactSceneTarget, _ kind: SceneNativeEvent, value: String) -> Bool
  {
    sent.append("\(kind == .controlinput ? "input" : "change") \(value)")
    return true
  }
  func runPosted(shown: Bool, activation: Bool, completion: @escaping (Bool) -> Void) {
    activations.append(activation)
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
    func fire(_ event: UIControl.Event) {
      let action = stepper.actions(forTarget: stepper, forControlEvent: event)![0]
      _ = stepper.perform(Selector(action))
    }
    func step(_ value: Double) {
      stepper.value = value
      fire(.valueChanged)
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
    fire(.touchDown)
    step(15)
    step(20)
    scene.form.value = 15
    scene.valueText = "15 cards"
    host.syncStepperFace(7)
    answer(1)
    expect(20, ["input 15.0", "input 20.0"], "held")
    precondition(stepper.accessibilityValue == "20")
    scene.form.value = 20
    scene.valueText = "20 cards"
    host.syncStepperFace(7)
    answer(1)
    precondition(host.activations == [false, false])
    fire(.touchUpInside)
    precondition(stepper.accessibilityValue == "20")
    answer(1)
    expect(20, ["change 20.0"], "released")
    precondition(host.activations == [false, false, true])
    precondition(stepper.accessibilityValue == "20 cards")

    // Back where it started, there is nothing to save.
    for end: UIControl.Event in [.touchUpOutside, .touchCancel] {
      fire(.touchDown)
      step(25)
      step(20)
      fire(end)
      answer(2)
      expect(20, ["input 25.0", "input 20.0"], "returned")
    }

    // Cancellation can arrive before or after the scene shows the preview.
    for shown in [false, true] {
      fire(.touchDown)
      step(25)
      if shown {
        scene.form.value = 25
        scene.valueText = "25 cards"
        host.syncStepperFace(7)
        answer(1)
        precondition(stepper.accessibilityValue == "25 cards")
      }
      fire(.touchCancel)
      expect(20, ["input 25.0", "input 20.0"], "cancelled, preview shown: \(shown)")
      precondition(host.activations.suffix(2) == [false, false])
      precondition(stepper.accessibilityValue == "20")
      scene.form.value = 20
      scene.valueText = "20 cards"
      host.syncStepperFace(7)
      answer(shown ? 1 : 2)
      precondition(stepper.accessibilityValue == "20 cards")
    }

    scene.covered = true
    stepper.isUserInteractionEnabled = false
    host.syncStepperFace(7)
    precondition(stepper.isEnabled)
    stepper.accessibilityIncrement()
    expect(20, [], "covered")
    scene.covered = false
    stepper.isUserInteractionEnabled = true

    // Lifting outside still commits once, even if the app keeps 20.
    fire(.touchDown)
    step(25)
    fire(.touchUpOutside)
    answer(2)
    expect(20, ["input 25.0", "change 25.0"], "released outside")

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

    /// Mounts another element at the last whole step of its range.
    func mount(_ low: Float, _ high: Float, by size: Float, at value: Float) {
      scene.item.generation += 1
      scene.form = ExactSceneFormControl(
        node: 7, flags: 4, value: value, min: low, max: high, step: size)
      host.syncStepperFace(7)
    }
    func saves(_ value: Float) -> [String] { ["input \(value)", "change \(value)"] }
    let ends: [(low: Float, high: Float, step: Float, last: Float, before: Float)] = [
      (0, 0.3, 0.1, 0.3, 0.2), (-0.3, 0, 0.1, 0, -0.1), (0, 19999, 10000, 10000, 0),
    ]
    for end in ends {
      mount(end.low, end.high, by: end.step, at: end.last)
      let top = stepper.value
      stepper.accessibilityIncrement()
      expect(top, [], "at the end of \(end)")
      fire(.touchDown)
      step(top + stepper.stepValue)
      fire(.touchUpInside)
      expect(top, [], "pressed at the end of \(end)")
      guard stepper.maximumValue == top else {
        print("\(end) reaches \(stepper.maximumValue)")
        exit(43)
      }
      stepper.accessibilityDecrement()
      expect(stepper.value, saves(end.before), "below the end of \(end)")
      stepper.accessibilityIncrement()
      expect(top, saves(end.last), "back at the end of \(end)")
      answer(4)
    }

    // Three additions of 0.1 to -0.3 miss 0.
    mount(-0.3, 0.3, by: 0.1, at: -0.3)
    fire(.touchDown)
    for _ in 0..<7 { step(stepper.value + stepper.stepValue) }
    expect(0.3, [-0.2, -0.1, 0.0, 0.1, 0.2, 0.3].map { "input \($0)" }, "held to the end")
    fire(.touchUpInside)
    expect(0.3, ["change 0.3"], "released at the end")
    answer(7)

    // Without a grid, a step ends at the maximum and keeps the fraction on the way.
    mount(0, 10.7, by: 0, at: 9.5)
    stepper.accessibilityIncrement()
    stepper.accessibilityIncrement()
    stepper.accessibilityIncrement()
    expect(10.7, saves(10.5) + saves(10.7), "any step")
    answer(4)

    if #available(iOS 17, *) {
      let sides: [(UInt32, UITraitEnvironmentLayoutDirection)] = [
        (SceneFlag.layoutRtl, .rightToLeft), (0, .leftToRight),
      ]
      for (flags, side) in sides {
        scene.item.flags = flags
        host.syncStepperFace(7)
        guard stepper.traitOverrides.layoutDirection == side else { exit(44) }
      }
    }

    // UIKit throws for a range of one value.
    scene.form = ExactSceneFormControl(node: 7, flags: 4, value: 3, min: 3, max: 3, step: 1)
    host.syncStepperFace(7)
    precondition(!stepper.isEnabled && stepper.accessibilityTraits.contains(.notEnabled))
    stepper.accessibilityIncrement()
    expect(3, [], "disabled")
  }
}
