import AppKit

/// AppKit steps again and again inside one mouse-down.
private final class MacStepper: NSStepper {
  override var canBecomeKeyView: Bool { isMacTabStop || super.canBecomeKeyView }

  override func mouseDown(with event: NSEvent) {
    let view = superview as? SceneStepperView
    view?.holdBegan()
    super.mouseDown(with: event)
    view?.holdEnded()
  }
}

/// A range drawn as a pair of arrows.
final class SceneStepperView: MacFormView, MacRangeControl {
  let stepper: NSStepper = MacStepper(frame: .zero)
  /// The value last shown or sent. AppKit also fires when a step at a limit changes nothing.
  private var last: Float = 0
  private var range: RangeSteps?
  /// The mouse button is down: the node it went down on and its value then.
  private var held: (node: UInt32, start: Float)?

  init(nodeId: UInt32, frame: NSRect = .zero) {
    stepper.valueWraps = false
    super.init(nodeId: nodeId, frame: frame, control: stepper, action: #selector(stepped))
  }

  override func resetForRecycle(newId: UInt32) {
    super.resetForRecycle(newId: newId)
    updateBounds(nil)
  }

  func updateBounds(_ row: ExactSceneFormControl?) {
    // A worker's answer to an earlier step must not take back a later one.
    guard held?.node != nodeId else { return }
    let row =
      row ?? ExactSceneFormControl(node: nodeId, flags: 4, value: 50, min: 0, max: 100, step: 1)
    let range = RangeSteps(row)
    self.range = range
    stepper.minValue = range.low
    stepper.maxValue = range.snapped(range.high)
    stepper.increment = range.step
    stepper.doubleValue = range.snapped(rangeDecimal(row.value))
    last = Float(stepper.doubleValue)
  }

  fileprivate func holdBegan() { held = (nodeId, last) }

  /// Saves the value the hold ended on, then takes what the scene shows.
  fileprivate func holdEnded() {
    if let held, held.node == nodeId, held.start != last, stepper.isEnabled {
      postMacControlValue(host: host, nodeId: nodeId, value: text, emitInput: false)
    }
    held = nil
    guard let host, host.views[nodeId] === self,
      let row: ExactSceneFormControl = host.snapshot?.row(nodeId, .formcontrol), row.flags & 4 != 0
    else { return }
    updateBounds(row)
    speakMacRange(self, host.snapshot)
  }

  private var text: String { String(last) }

  @objc private func stepped() {
    guard let range, held == nil || held?.node == nodeId else { return }
    // AppKit adds in binary, so a sum can miss the decimal step it stands for.
    stepper.doubleValue = range.snapped(stepper.doubleValue)
    let next = Float(stepper.doubleValue)
    guard next != last else { return }
    last = next
    send(text, commit: held == nil)
    speakMacRange(self, host?.snapshot)
  }
}
