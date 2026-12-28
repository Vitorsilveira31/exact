import UIKit

/// A selectable text whose pills hear a press.
final class PressParagraph: SelectableParagraph {
  override func display(_ content: NSAttributedString) {
    super.display(content)
    setNeedsLayout()
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    let pills = pressedPills(textStorage) {
      frame(ofPillAt: $0.location)?.intersection(bounds)
    }
    AtomControl.lay(pills, over: self)
  }
}

@MainActor func paragraphType(_ host: SessionView, _ base: UIView.Type) -> UIView.Type {
  PressParagraph.self
}
