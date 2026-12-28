import AppKit

/// Remember native value assignments as well as those from the scene.
class MacChoiceBox: MacDisclosureBox {
  private var number: NSNumber?
  private var otherValue = false

  override func setAccessibilityValue(_ value: Any?) {
    number = value as? NSNumber
    otherValue = value != nil && number == nil
    super.setAccessibilityValue(value)
  }

  func applyChoiceValue(_ value: NSNumber?) {
    if otherValue || number != value { setAccessibilityValue(value) }
  }

  override func resetForRecycle(newId: UInt32) {
    super.resetForRecycle(newId: newId)
    applyChoiceValue(nil)
  }
}

/// A false value is meaningful for a radio button. An ordinary push button
/// has no value. Clear both properties when a view takes on another role.
@MainActor func syncMacChoice(_ view: SceneControlView, _ snapshot: Snapshot) {
  let id = view.nodeId
  let authored: ExactSceneAuthored? = snapshot.row(id, .authored)
  let on = ((authored?.state ?? 0) & macChoiceMask) != 0
  let role = snapshot.role(id)
  let hasValue = on || role == .radio || role == .checkbox || role == .tab || role == .option
  if view.choiceSelected != on { view.setAccessibilitySelected(on) }
  view.applyChoiceValue(hasValue ? NSNumber(value: on) : nil)
}

/// Only the default bezel uses this indication. The thicker edge distinguishes
/// selection even when the system accent is gray.
@MainActor func paintMacChoice(_ view: SceneControlView, _ layer: CALayer, _ pressed: Bool) {
  guard view.choiceSelected else { return }
  let accent = NSColor.controlAccentColor
  layer.backgroundColor = accent.withAlphaComponent(pressed ? 0.32 : 0.16).cgColor
  layer.borderColor = accent.cgColor
  layer.borderWidth = 2
}
