import AppKit

/// Lets VoiceOver read the `aria-valuetext` of a slider or a stepper in place of its number.
/// The cell of either control is its accessibility element.
/// https://developer.apple.com/documentation/appkit/nsaccessibilityprotocol/accessibilityvaluedescription()
@MainActor func speakMacRange(_ view: MacFormView, _ snapshot: Snapshot?) {
  let form: ExactSceneFormControl? = snapshot?.row(view.nodeId, .formcontrol)
  let text = snapshot?.text(view.nodeId) ?? ""
  // Until the engine answers a change, the text still names the value before it.
  let current = !text.isEmpty && form?.value == Float(view.control.doubleValue)
  let next = current ? text : nil
  guard let cell = view.control.cell else { return }
  let last = cell.accessibilityValueDescription()
  guard next != last else { return }
  cell.setAccessibilityValueDescription(next)
  // VoiceOver may have read the number already.
  if last == nil { NSAccessibility.post(element: cell, notification: .valueChanged) }
}
