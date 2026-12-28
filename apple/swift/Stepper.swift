import UIKit

/// A range drawn as plus and minus buttons. VoiceOver reads and adjusts it as one element.
final class SceneStepper: UIStepper {
  private weak var host: SessionView?
  private var identity: (node: UInt32, generation: UInt32) = (0, 0)
  /// Held down, a button can step again before the scene shows the last step.
  private var unanswered = 0
  private var range: RangeSteps?
  /// The value last shown or sent.
  private var last: Float = 0
  /// The value when the finger went down, while it is down.
  private var held: Float?

  override init(frame: CGRect) {
    super.init(frame: frame)
    isAccessibilityElement = true
    addTarget(self, action: #selector(began), for: .touchDown)
    addTarget(self, action: #selector(stepped), for: .valueChanged)
    addTarget(self, action: #selector(ended), for: [.touchUpInside, .touchUpOutside])
    addTarget(self, action: #selector(cancelled), for: .touchCancel)
  }

  required init?(coder: NSCoder) { preconditionFailure("create steppers programmatically") }

  override var accessibilityTraits: UIAccessibilityTraits {
    get { isEnabled ? .adjustable : [.adjustable, .notEnabled] }
    set {}
  }

  override var accessibilityValue: String? {
    get {
      let text = linksSliderText() && unanswered == 0 ? host?.snapshot?.text(identity.node) : nil
      return text.flatMap { $0.isEmpty ? nil : $0 } ?? last.formatted()
    }
    set {}
  }

  override func accessibilityIncrement() { adjust(stepValue) }
  override func accessibilityDecrement() { adjust(-stepValue) }

  private func adjust(_ by: Double) {
    guard isEnabled, isUserInteractionEnabled else { return }
    value += by
    stepped()
  }

  fileprivate func show(
    _ form: ExactSceneFormControl, _ id: (UInt32, UInt32), enabled: Bool, in host: SessionView
  ) {
    self.host = host
    if identity != id { (unanswered, held) = (0, nil) }
    identity = id
    let range = RangeSteps(form)
    let top = range.snapped(range.high)
    isEnabled = enabled && top > range.low
    if !isEnabled || host.snapshot?.inert(id.0) == true { held = nil }
    guard unanswered == 0, held == nil else { return }
    self.range = range
    stepValue = range.step
    // UIKit throws unless the minimum stays below the maximum.
    maximumValue = .greatestFiniteMagnitude
    minimumValue = range.low
    maximumValue = top > range.low ? top : range.low + range.step
    value = range.snapped(rangeDecimal(form.value))
    last = Float(value)
  }

  @objc private func began() { held = last }

  /// A held button sends `input` for each step and `change` when it is let go, as a slider does.
  /// VoiceOver sends both at once.
  @objc private func stepped() {
    guard let range else { return }
    // UIKit adds in binary, so a sum can miss the decimal step it stands for.
    value = range.snapped(value)
    let next = Float(value)
    guard next != last else { return }
    last = next
    send(held == nil ? [.controlinput, .controlchange] : [.controlinput])
  }

  @objc private func ended() { finish(cancelled: false) }
  @objc private func cancelled() { finish(cancelled: true) }

  private func finish(cancelled: Bool) {
    guard let start = held else { return }
    held = nil
    if start == last {
      if unanswered == 0 { host?.syncStepperFace(identity.node) }
    } else if cancelled {
      last = start
      value = range?.snapped(rangeDecimal(start)) ?? value
      send([.controlinput])
    } else {
      send([.controlchange])
    }
  }

  private func send(_ kinds: [SceneNativeEvent]) {
    guard isEnabled, let host, host.views[identity.node] === self else { return }
    let sent = identity
    let target = host.snapshot.flatMap { $0.inert(sent.node) ? nil : $0.nativeTarget(sent.node) }
    let text = String(last)
    let runs = kinds.filter { kind in
      target.map { host.postNativeInput($0, kind, value: text) } ?? false
    }.count
    guard runs > 0 else { return host.syncStepperFace(sent.node) }
    unanswered += runs
    for _ in 0..<runs {
      // A step of a held button is no choice yet, so it cannot start a module's screen.
      host.runPosted(shown: true, activation: kinds.contains(.controlchange)) { [weak self] _ in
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
    let enabled = node.flags & SceneFlag.disabled == 0
    stepper.accessibilityLabel = snapshot.name(id)
    // UIKit orders the two buttons by this trait and ignores semanticContentAttribute.
    if #available(iOS 17, *) {
      stepper.traitOverrides.layoutDirection =
        node.flags & SceneFlag.layoutRtl != 0 ? .rightToLeft : .leftToRight
    }
    stepper.show(form, (id, node.generation), enabled: enabled, in: self)
  }
}
