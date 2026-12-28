import UIKit

/// A field whose pills hear a press. A press leaves the focus and the selection where they are.
class PressTextArea: AtomTextArea {
  fileprivate var presses: [FieldPress] = [] { didSet { setNeedsLayout() } }

  override func layoutSubviews() {
    super.layoutSubviews()
    let pills = presses.enumerated().compactMap { order, pill -> PressedPill? in
      guard markedTextRange == nil, let frame = frame(ofPillAt: pill.press.start),
        !frame.isEmpty
      else { return nil }
      return PressedPill(
        host: textInputHost, press: pill.press, source: pill.source, name: pill.name, order: order,
        frame: frame)
    }
    AtomControl.lay(pills, over: self)
  }

  // A composition takes the controls away before the text has another size.
  override func setMarkedText(_ text: String?, selectedRange: NSRange) {
    super.setMarkedText(text, selectedRange: selectedRange)
    setNeedsLayout()
  }

  // A drag that starts on a pill scrolls the field.
  override func touchesShouldCancel(in view: UIView) -> Bool {
    isAtomControl(view) || super.touchesShouldCancel(in: view)
  }
}

@MainActor func readPresses(
  _ area: AtomTextArea, _ atoms: FieldAtoms, _ id: UInt32, plain: Bool
) {
  (area as? PressTextArea)?.presses = atoms.presses(id, area.textStorage, plain: plain)
}
