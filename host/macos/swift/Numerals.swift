import SwiftUI

// Only the measured parent participates in hit testing and accessibility.
final class MacDigitInk: NSHostingView<NumericText> {
  override func isAccessibilityElement() -> Bool { false }
  override func accessibilityChildren() -> [Any]? { [] }
}

final class MacNumerals: NSView {
  var mode: UInt32 = 0
  private(set) var digits: NSHostingView<NumericText>?

  override func hitTest(_ point: NSPoint) -> NSView? { nil }
  override func isAccessibilityElement() -> Bool { false }

  func show(_ text: String, _ font: NSFont, _ ink: CGColor, _ origin: CGPoint) {
    let content = NumericText(
      text: text, font: Font(font), ink: Color(cgColor: ink), alignment: .topLeading,
      countdown: mode == 2, previous: digits?.rootView.text,
      reduceMotion: NSWorkspace.shared.accessibilityDisplayShouldReduceMotion, baseline: origin.y)
    if let digits {
      digits.rootView = content
    } else {
      let child = MacDigitInk(rootView: content)
      child.sizingOptions = []
      addSubview(child)
      digits = child
    }
    guard let superview else { return }
    frame = superview.bounds
    digits?.frame = CGRect(
      x: origin.x, y: 0, width: max(0, bounds.width - origin.x),
      height: bounds.height)
  }
}

@MainActor func macNumber(_ view: NSView) -> MacNumerals? {
  view.subviews.first { $0 is MacNumerals } as? MacNumerals
}

@MainActor func bindMacNumber(_ view: NSView, _ mode: UInt32) {
  let existing = macNumber(view)
  guard mode != 0 else {
    if let existing {
      existing.removeFromSuperview()
      view.needsDisplay = true
    }
    return
  }
  let number = existing ?? MacNumerals()
  if existing == nil { view.addSubview(number) }
  if number.mode != mode {
    number.mode = mode
    view.needsDisplay = true
  }
}

@MainActor func presentMacNumber(_ view: SceneTextView, _ label: MacLabel) -> Bool {
  guard let number = macNumber(view) else { return false }
  let attributed = view.readerText(label)
  let (_, origins) = view.textLines(label, attributed)
  guard let origin = origins.first else { return false }
  let ink = attributed.attribute(.foregroundColor, at: 0, effectiveRange: nil) as? NSColor
  number.show(label.text, label.font, (ink ?? .labelColor).cgColor, origin)
  return true
}
