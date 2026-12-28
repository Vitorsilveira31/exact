import UIKit

// UIKit leaves a font's line gap out of its lines. Text in such a font uses this
// height in place of an authored one. Fonts without a gap have no value.
func normalLineHeight(_ font: UIFont) -> CGFloat? {
  normalBox(font as CTFont).map { $0.above + $0.below }
}

func normalLineHeight(_ text: NSAttributedString, _ strut: UIFont) -> CGFloat? {
  normalLineHeight(text, strut as CTFont)
}

/// An editor uses its own font even when a fallback glyph is taller.
func normalLineHeight(_ font: UIFont, _ text: String?) -> CGFloat? {
  guard let text, !text.utf8.allSatisfy({ $0 < 128 }) else { return normalLineHeight(font) }
  return normalLineHeight(NSAttributedString(string: text, attributes: [.font: font]), font)
}

/// Whether a field has the line of its font. `UITextField` centers its text and caret in it.
func takesNormalLine(
  _ paragraph: ExactSceneMeasureParagraph, _ font: @autoclosure () -> UIFont
) -> Bool {
  paragraph.strut.line_height_set == 0 && normalLineHeight(font()) != nil
}

func strutted(_ text: NSAttributedString, _ strut: UIFont) -> NSAttributedString {
  strutted(text, strut as CTFont, field: false)
}

/// TextKit adds the line gap to a line with a fixed height, and places a baseline offset as in a
/// label only without the gap. The caret and the selection keep the control's own geometry.
@MainActor func placesNormalLines(
  _ editor: UITextView, _ font: UIFont, _ attributes: [NSAttributedString.Key: Any]
) -> Bool {
  let height = (attributes[.paragraphStyle] as? NSParagraphStyle)?.maximumLineHeight ?? 0
  editor.textLayoutManager?.usesFontLeading = height == 0 || font.leading <= 0
  guard height > 0, height == normalLineHeight(font), let offset = attributes[.baselineOffset]
  else { return false }
  let range = NSRange(location: 0, length: editor.textStorage.length)
  editor.textStorage.addAttribute(.baselineOffset, value: offset, range: range)
  editor.typingAttributes[.baselineOffset] = offset
  return true
}

#if TYPOGRAPHY
  extension PlainTypographyLabel: NSLayoutManagerDelegate {
    /// Gives each line of a text with a strut the box of its own fonts. `SelectionLayout` asks too.
    func layoutManager(
      _ manager: NSLayoutManager, shouldSetLineFragmentRect line: UnsafeMutablePointer<CGRect>,
      lineFragmentUsedRect used: UnsafeMutablePointer<CGRect>,
      baselineOffset: UnsafeMutablePointer<CGFloat>, in container: NSTextContainer,
      forGlyphRange glyphs: NSRange
    ) -> Bool {
      guard let text = manager.textStorage, text.length > 0,
        let strut = text.attribute(lineStrut, at: 0, effectiveRange: nil) as? UIFont
      else { return false }
      var row = manager.characterRange(forGlyphRange: glyphs, actualGlyphRange: nil)
      let last = NSMaxRange(row) == text.length
      // TextKit shortens a line with all of the text that is left. Only the words that wrap into
      // the line make its height.
      if last, container.maximumNumberOfLines > 1, container.lineBreakMode == .byTruncatingTail {
        let rest = CTTypesetterCreateWithAttributedString(text.attributedSubstring(from: row))
        row.length = CTTypesetterSuggestLineBreak(rest, 0, container.size.width)
      }
      var fonts = [strut]
      text.enumerateAttribute(.font, in: row) { font, _, _ in
        if let font = font as? UIFont { fonts.append(font) }
      }
      let box = lineBox(fonts)
      let style = text.attribute(.paragraphStyle, at: row.location, effectiveRange: nil)
      let room = last ? 0 : (style as? NSParagraphStyle)?.lineSpacing ?? 0
      used.pointee.size.height = box.above + box.below
      line.pointee.size.height = box.above + box.below + room
      baselineOffset.pointee = box.above
      return true
    }
  }

  /// The lines of a text with a strut. A label gives all lines of a paragraph the same limits, so
  /// TextKit places these.
  func normalLines(
    _ host: PlainTypographyLabel, _ label: UILabel, _ width: CGFloat
  ) -> (size: CGSize, baseline: CGFloat, draw: (CGPoint) -> Void)? {
    guard let text = label.attributedText, text.length > 0,
      text.attribute(lineStrut, at: 0, effectiveRange: nil) != nil,
      let style = text.attribute(.paragraphStyle, at: 0, effectiveRange: nil) as? NSParagraphStyle
    else { return nil }
    let storage = NSTextStorage(attributedString: text)
    let all = NSRange(location: 0, length: text.length)
    if label.numberOfLines > 1, label.lineBreakMode == .byTruncatingTail {
      // The container shortens the last line. The paragraph itself would shorten its first.
      let wrapping = style.mutableCopy() as! NSMutableParagraphStyle
      wrapping.lineBreakMode = .byWordWrapping
      storage.addAttribute(.paragraphStyle, value: wrapping, range: all)
    }
    text.enumerateAttribute(.foregroundColor, in: all) { color, range, _ in
      guard color == nil, let ink = label.textColor else { return }
      storage.addAttribute(.foregroundColor, value: ink, range: range)
    }
    let container = NSTextContainer(
      size: CGSize(width: width.isFinite ? width : 1e7, height: 1e7))
    container.lineFragmentPadding = 0
    container.maximumNumberOfLines = label.numberOfLines
    container.lineBreakMode = label.lineBreakMode
    let layout = NSLayoutManager()
    layout.delegate = host
    layout.addTextContainer(container)
    storage.addLayoutManager(layout)
    let glyphs = layout.glyphRange(for: container)
    guard glyphs.length > 0 else { return nil }
    let end = layout.lineFragmentUsedRect(forGlyphAt: NSMaxRange(glyphs) - 1, effectiveRange: nil)
    let size = CGSize(width: layout.usedRect(for: container).width, height: end.maxY)
    return (
      size, layout.location(forGlyphAt: 0).y,
      { origin in
        // The storage owns the layout manager.
        withExtendedLifetime(storage) {
          layout.drawBackground(forGlyphRange: glyphs, at: origin)
          layout.drawGlyphs(forGlyphRange: glyphs, at: origin)
        }
      }
    )
  }
#endif
