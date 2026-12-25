import AppKit

/// AppKit steps again and again inside one mouse-down.
private final class MacStepper: NSStepper {
  private(set) var held = false

  override var canBecomeKeyView: Bool { isMacTabStop || super.canBecomeKeyView }

  override func mouseDown(with event: NSEvent) {
    held = true
    super.mouseDown(with: event)
    held = false
    (superview as? SceneStepperView)?.released()
  }
}

/// A range drawn as a pair of arrows.
final class SceneStepperView: MacFormView, MacRangeControl {
  let stepper: NSStepper = MacStepper(frame: .zero)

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
    guard (stepper as? MacStepper)?.held != true else { return }
    // Steps of 0.1 go from 0.3 to 0.2 in decimals. In Float they miss it.
    let decimal = { (number: Float) in Double(String(number)) ?? 0 }
    let lower = decimal(row?.min ?? 0)
    let step = row.map { $0.step > 0 ? decimal($0.step) : 1 } ?? 1
    // The last whole step, with room for rounding.
    let steps = ((decimal(row?.max ?? 100) - lower) / step + 1e-4).rounded(.down)
    stepper.minValue = lower
    stepper.maxValue = lower + max(steps, 0) * step
    stepper.increment = step
    stepper.doubleValue = decimal(row?.value ?? 50)
  }

  /// Takes what the scene showed while the button was down.
  fileprivate func released() {
    guard let host, host.views[nodeId] === self,
      let row: ExactSceneFormControl = host.snapshot?.row(nodeId, .formcontrol), row.flags & 4 != 0
    else { return }
    updateBounds(row)
  }

  @objc private func stepped() { send(String(Float(stepper.doubleValue))) }
}
