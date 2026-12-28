import UIKit

@inline(__always) private func needsDismissalPan(_: some UITextView) -> Bool { false }

class GrowingTextArea: SceneTextArea {
  #if TYPOGRAPHY
    private struct Line: Equatable {
      let font: UIFont
      let height: CGFloat?
      let spacing: CGFloat
      let alignment: NSTextAlignment
    }
    private var line: Line?

    override func textInputApplyStyle(
      font: UIFont, adjustsFont: Bool, color: UIColor, alignment: NSTextAlignment?
    ) {
      super.textInputApplyStyle(
        font: font, adjustsFont: adjustsFont, color: color, alignment: alignment)
      guard markedTextRange == nil else { return }
      let id = UInt32(clamping: tag)
      let scene = textInputHost?.snapshot
      let hints: ExactSceneFieldHints? = scene?.row(id, .fieldhints)
      let row: ExactSceneTextStyle? = scene?.row(id, .textstyle)
      let next = row.flatMap { r -> Line? in
        let authored = hints?.content_sizing == 1 ? CGFloat(r.line_height) : nil
        let height = r.line_height_set == 0 ? normalLineHeight(font) : authored
        guard height != nil || r.spacing != 0 else { return nil }
        return Line(
          font: font, height: height, spacing: CGFloat(r.spacing), alignment: textAlignment)
      }
      if line != next {
        line = next
        applyEditorLineMetrics(self, font, next?.height, next?.spacing ?? 0)
        let value = placeholderLabel.text ?? ""
        if next == nil { placeholderLabel.attributedText = nil }
        textInputSetPlaceholder(value, colour: placeholderLabel.textColor)
      }
    }

    override var text: String! {
      didSet {
        if let line, let font, markedTextRange == nil {
          applyEditorLineMetrics(self, font, line.height, line.spacing)
        }
      }
    }

    override func textInputSetPlaceholder(_ value: String, colour: UIColor?) {
      super.textInputSetPlaceholder(value, colour: colour)
      guard let line else { return }
      placeholderLabel.attributedText = NSAttributedString(
        string: value,
        attributes: editorLineAttributes(line.font, line.height, line.alignment, line.spacing))
    }
  #endif

  private var laidOutHeight: CGFloat?

  override func textInputResetRecycled() {
    super.textInputResetRecycled()
    laidOutHeight = nil
  }

  private var textHeight: CGFloat {
    sizeThatFits(CGSize(width: bounds.width, height: .greatestFiniteMagnitude)).height
  }

  fileprivate var changesLines: Bool {
    guard let laidOutHeight, window != nil, markedTextRange == nil else { return false }
    let pixel = 1 / max(1, traitCollection.displayScale)
    let height = textHeight
    // Once the editor overflows, only a return below its box can shrink it.
    if laidOutHeight > bounds.height + pixel { return height < bounds.height - pixel }
    return abs(height - laidOutHeight) > pixel
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    let hints: ExactSceneFieldHints? = textInputHost?.snapshot?.row(
      UInt32(clamping: tag), .fieldhints)
    // A non-scrolling UITextView can retain its old contentSize after an assignment.
    laidOutHeight = hints?.content_sizing == 1 ? textHeight : nil
    let pixel = 1 / max(1, traitCollection.displayScale)
    let scroll =
      needsDismissalPan(self) || (laidOutHeight.map { $0 - bounds.height > pixel } ?? true)
    if isScrollEnabled != scroll { isScrollEnabled = scroll }
    if !scroll && contentOffset != .zero { contentOffset = .zero }
  }
}

extension SessionView {
  func runFieldEdit(_ id: UInt32) {
    // UIKit can commit the new line before a queued turn resizes its box.
    guard postedRuns == 0, acknowledgement == nil, !publication.unapplied, !applyingRevision,
      composingFields[id] == nil, let area = views[id] as? GrowingTextArea, area.changesLines
    else { return runPosted(shown: true) }
    guard UIView.areAnimationsEnabled, !UIAccessibility.isReduceMotionEnabled else {
      return runPosted(shown: true, immediately: true)
    }
    UIViewPropertyAnimator(
      duration: 0.25, controlPoint1: CGPoint(x: 0.2, y: 0.9), controlPoint2: CGPoint(x: 0.3, y: 1)
    ) {
      self.joining(true) { self.runPosted(shown: true, immediately: true) }
    }.startAnimation()
  }
}
