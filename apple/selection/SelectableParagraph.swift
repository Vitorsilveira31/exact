import UIKit

@MainActor private func paragraphType(_: some UIView, _: UIView.Type) -> UIView.Type {
  SelectableParagraph.self
}

@MainActor class SelectableParagraph: UITextView {
  weak var readingHost: SessionView?

  func resetForReuse() {
    observeParagraph(self, nil, 0)
    readingHost = nil
    if isFirstResponder { resignFirstResponder() }
    isAccessibilityElement = true
    accessibilityTraits = .staticText
    selectedRange = NSRange()
  }

  func formatted(_ source: NSAttributedString, _ host: SessionView, _ id: UInt32, _ white: UInt32)
    -> NSAttributedString
  {
    #if TYPOGRAPHY
      return paragraphText(level(source), white)
    #else
      return source
    #endif
  }

  /// A label centres its text in a fixed line height with a raised baseline, which makes the
  /// wrapped lines of TextKit 2 shorter. Here the whole text moves up instead. A text view ignores
  /// a negative `textContainerInset`.
  private func level(_ source: NSAttributedString) -> NSAttributedString {
    let all = NSRange(location: 0, length: source.length)
    var lift: CGFloat = 0
    source.enumerateAttribute(.baselineOffset, in: all) { value, _, _ in
      lift = value as? CGFloat ?? lift
    }
    if contentInset.top != -lift {
      contentInset.top = -lift
      contentOffset.y = lift
    }
    if lift == 0 { return source }
    let level = NSMutableAttributedString(attributedString: source)
    level.removeAttribute(.baselineOffset, range: all)
    return level
  }

  override init(frame: CGRect, textContainer: NSTextContainer?) {
    super.init(frame: frame, textContainer: textContainer)
    isAccessibilityElement = true
    accessibilityTraits = .staticText
    isEditable = false
    isSelectable = true
    isScrollEnabled = false
    backgroundColor = .clear
    contentInsetAdjustmentBehavior = .never
    textContainerInset = .zero
    self.textContainer.lineFragmentPadding = 0
  }

  required init?(coder: NSCoder) { preconditionFailure("create the paragraph from scene text") }

  func display(_ content: NSAttributedString) {
    if let range = replaceParagraph(content, in: textStorage, keeping: selectedRange) {
      selectedRange = range
    }
  }
}

@MainActor func selectableParagraphType(_ host: SessionView, _ id: UInt32, _ type: UIView.Type)
  -> UIView.Type
{
  let text: ExactSceneText? = host.snapshot?.row(id, .text)
  guard (text?.selectable ?? 0) != 0 else { return type }
  return paragraphType(host, type)
}

@MainActor func applySelectableParagraph(_ host: SessionView, _ id: UInt32, _ view: UIView) {
  guard let paragraph = view as? SelectableParagraph, let snapshot = host.snapshot else { return }
  defer { observeParagraph(paragraph, host, id) }
  paragraph.readingHost = host
  let row = host.textStyle(id)
  let font = host.platformFont(id)
  let white = row?.whitespace ?? 0
  let a = row?.alignment ?? 0
  let alignment: NSTextAlignment = a == 0 ? .natural : textAlignment(a - 1)
  let text = snapshot.text(id)
  let links = ParagraphLinks(snapshot, id)
  func display(_ attributes: [NSAttributedString.Key: Any]) {
    let source = links.applying(.link, to: NSAttributedString(string: text, attributes: attributes))
    paragraph.display(paragraph.formatted(atomText(host, id, source, paragraph), host, id, white))
  }
  let ink: ExactSceneTextColour? = snapshot.row(id, .textcolour)
  #if TYPOGRAPHY
    let height = row.flatMap { $0.line_height_set == 0 ? nil : CGFloat($0.line_height) }
    let (lines, mode) = paragraphSettings(row?.clamp ?? 0, row?.overflow ?? 0, white)
    let container = paragraph.textContainer
    if container.maximumNumberOfLines != lines { container.maximumNumberOfLines = lines }
    if container.lineBreakMode != mode { container.lineBreakMode = mode }
    var attributes = lineAttributes(
      font, height, alignment, mode, CGFloat(row?.spacing ?? 0),
      host.writingDirection(id), hyphenate: row?.hyphens == SceneKernelHyphens.auto.rawValue,
      tightening: tightens(row?.numeric ?? 0) ?? false)
    attributes.merge(textDecoration(row?.decoration ?? 0)) { _, new in new }
    attributes[.foregroundColor] = host.labelInk(ink)
    markLanguage(&attributes, snapshot, id)
    display(attributes)
  #else
    let style = NSMutableParagraphStyle()
    style.alignment = alignment
    style.lineBreakStrategy = []
    display([.font: font, .paragraphStyle: style, .foregroundColor: host.labelInk(ink)])
  #endif
}

@MainActor func resetRecycledParagraph(_ host: SessionView, _ view: UIView) {
  guard let paragraph = view as? SelectableParagraph else { return }
  paragraph.resetForReuse()
}

@inline(__always) private func observeParagraph(_: some UIView, _: SessionView?, _: UInt32) {}

// A text with inline atoms links the concrete overload.
@inline(__always) private func atomText<T>(_: some UIView, _: UInt32, _ source: T, _: UIView) -> T {
  source
}

// An app with `lang` links the concrete overload.
@inline(__always) private func markLanguage<T>(_: inout T, _: Snapshot, _: UInt32) {}
