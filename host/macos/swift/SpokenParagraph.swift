import AppKit

extension MacParagraph {
  /// The reader of a selectable text speaks for it (LLP 1172.015 E3).
  override func accessibilityAttributedString(for range: NSRange) -> NSAttributedString? {
    let read = super.accessibilityAttributedString(for: range)
    guard let read, let spoken = superview.flatMap({ MacSpokenText.held($0) }),
      spoken.string == string,
      read.length == range.length, NSMaxRange(range) <= spoken.length
    else { return read }
    let result = NSMutableAttributedString(attributedString: read)
    spoken.enumerateAttributes(in: range) { attributes, part, _ in
      let at = NSRange(location: part.location - range.location, length: part.length)
      result.addAttributes(attributes, range: at)
    }
    return result
  }
}
