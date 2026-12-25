import UIKit

/// A range drawn as plus and minus buttons. VoiceOver reads and adjusts it as one element.
final class SceneStepper: UIStepper {
  private weak var host: SessionView?
  private var identity: (node: UInt32, generation: UInt32) = (0, 0)
  /// Held down, a button can step again before the scene shows the last step.
  private var unanswered = 0

  override init(frame: CGRect) {
    super.init(frame: frame)
    isAccessibilityElement = true
    addTarget(self, action: #selector(stepped), for: .valueChanged)
  }

  required init?(coder: NSCoder) { preconditionFailure("create steppers programmatically") }

  override var accessibilityTraits: UIAccessibilityTraits {
    get { isEnabled ? .adjustable : [.adjustable, .notEnabled] }
    set {}
  }

  override var accessibilityValue: String? {
    get {
      let text = linksSliderText() && unanswered == 0 ? host?.snapshot?.text(identity.node) : nil
      return text.flatMap { $0.isEmpty ? nil : $0 } ?? Float(value).formatted()
    }
    set {}
  }

  override func accessibilityIncrement() { adjust(stepValue) }
  override func accessibilityDecrement() { adjust(-stepValue) }

  private func adjust(_ by: Double) {
    let next = min(max(value + by, minimumValue), maximumValue)
    guard isEnabled, next != value else { return }
    value = next
    stepped()
  }

  fileprivate func show(
    _ form: ExactSceneFormControl, _ id: (UInt32, UInt32), enabled: Bool, in host: SessionView
  ) {
    self.host = host
    if identity != id { unanswered = 0 }
    identity = id
    // Steps of 0.1 go from 0.3 to 0.2 in decimals. In Float they miss it.
    let decimal = { (number: Float) in Double(String(number)) ?? 0 }
    let low = decimal(form.min)
    let step = form.step > 0 ? decimal(form.step) : 1
    // The last whole step, with room for rounding.
    let steps = ((decimal(form.max) - low) / step + 1e-4).rounded(.down)
    isEnabled = enabled && steps > 0
    guard unanswered == 0 else { return }
    stepValue = step
    // UIKit throws unless the minimum stays below the maximum.
    maximumValue = .greatestFiniteMagnitude
    minimumValue = low
    maximumValue = low + max(steps, 1) * step
    value = decimal(form.value)
  }

  /// A step is the range's `input` and then its `change`, as a browser's arrow key is.
  @objc private func stepped() {
    guard isEnabled, let host, host.views[identity.node] === self else { return }
    let sent = identity
    let target = host.snapshot.flatMap { $0.inert(sent.node) ? nil : $0.nativeTarget(sent.node) }
    let text = String(Float(value))
    let runs = [SceneNativeEvent.controlinput, .controlchange].filter { kind in
      target.map { host.postNativeInput($0, kind, value: text) } ?? false
    }.count
    guard runs > 0 else { return host.syncStepperFace(sent.node) }
    unanswered += runs
    for _ in 0..<runs {
      host.runPosted(shown: true, activation: true) { [weak self] _ in
        guard let self, self.identity == sent else { return }
        self.unanswered -= 1
        // An action can keep the old value.
        if self.unanswered == 0 { self.host?.syncStepperFace(sent.node) }
      }
    }
  }
}

extension SessionView {
  func syncStepperFace(_ id: UInt32) {
    guard let stepper = views[id] as? SceneStepper, let snapshot, let node = snapshot.node(id),
      let form: ExactSceneFormControl = snapshot.row(id, .formcontrol)
    else { return }
    let enabled = node.flags & SceneFlag.disabled == 0 && !snapshot.inert(id)
    stepper.accessibilityLabel = snapshot.name(id)
    stepper.show(form, (id, node.generation), enabled: enabled, in: self)
  }
}
