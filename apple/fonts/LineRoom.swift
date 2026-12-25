#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

// The engine sends `line-height="-exact-gap(4px)"` as a line height less than zero. Its bits hold
// the height of a line and the room before the next one, in 1/64 point.
private func lineBits(_ height: CGFloat?) -> UInt32? {
  guard let height, height < 0 else { return nil }
  return Float(height).bitPattern
}

func lineRoom(_ height: CGFloat?) -> CGFloat { CGFloat((lineBits(height) ?? 0) & 0x7fff) / 64 }

/// The height of every line, or nil where the font gives it.
func fixedLine(_ height: CGFloat?) -> CGFloat? {
  guard let bits = lineBits(height) else { return height }
  let line = bits >> 15 & 0xffff
  return line == 0 ? nil : CGFloat(line) / 64
}

func lineRoom(_ paragraph: NSParagraphStyle) -> CGFloat { paragraph.lineSpacing }

func spaceLines(_ text: NSAttributedString, _ gap: CGFloat) -> NSAttributedString {
  guard gap > 0, text.length > 0 else { return text }
  let spaced = NSMutableAttributedString(attributedString: text)
  let all = NSRange(location: 0, length: text.length)
  text.enumerateAttribute(.paragraphStyle, in: all) { value, range, _ in
    let style = (value as? NSParagraphStyle)?.mutableCopy() as? NSMutableParagraphStyle
    guard let style else { return }
    style.lineSpacing = gap
    spaced.addAttribute(.paragraphStyle, value: style, range: range)
  }
  return spaced
}
