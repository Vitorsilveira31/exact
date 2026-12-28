import AppKit

/// The style and baseline offset that give each line of a TextKit view the box of `font`. TextKit
/// adds the line gap to a line with a fixed height, so its view leaves the gap out.
func normalLine(_ font: NSFont) -> (height: CGFloat, offset: CGFloat)? {
  normalBox(font as CTFont).map { ($0.above + $0.below, $0.below + font.descender) }
}

@MainActor func omitsLineGap(_ view: NSTextView, _ omits: Bool) {
  guard let layout = view.textLayoutManager, layout.usesFontLeading == omits else { return }
  layout.usesFontLeading = !omits
}

/// The text of a paragraph's reader on the lines that its label measures. Lines of several heights
/// stay as TextKit places them.
@MainActor func readerLines(_ text: NSAttributedString, _ reader: NSTextView)
  -> NSAttributedString
{
  guard text.length > 0,
    let strut = text.attribute(lineStrut, at: 0, effectiveRange: nil) as? NSFont,
    let style = text.attribute(.paragraphStyle, at: 0, effectiveRange: nil) as? NSParagraphStyle
  else { return text }
  let line = normalLineHeight(text, strut as CTFont).flatMap { _ in normalLine(strut) }
  let fixed = style.maximumLineHeight > 0
  omitsLineGap(reader, fixed || line != nil)
  guard !fixed, let line, let paragraph = style.mutableCopy() as? NSMutableParagraphStyle
  else { return text }
  (paragraph.minimumLineHeight, paragraph.maximumLineHeight) = (line.height, line.height)
  let result = NSMutableAttributedString(attributedString: text)
  result.addAttributes(
    [.paragraphStyle: paragraph, .baselineOffset: line.offset],
    range: NSRange(location: 0, length: text.length))
  return result
}
