import UIKit

typealias PlatformFont = UIFont

extension SessionView {
  /// Where a field draws `range` of its text, from the top left of this view.
  func rangeFrame(_ id: UInt32, _ generation: UInt32, _ range: NSRange) -> CGRect? {
    guard snapshot?.node(id)?.generation == generation, let field = views[id] as? any TextInputView,
      field.window != nil, !field.textInputIsSecure,
      NSMaxRange(range) <= field.textInputText.utf16.count
    else { return nil }
    let box = (field as? UITextView).flatMap(areaFrame) ?? lineFrame(field, range)
    return box.map { field.convert($0, to: self) }

    func areaFrame(_ area: UITextView) -> CGRect? {
      let text = area.textStorage
      let box = area.textLayoutManager?.frame(of: range) { at in
        at < text.length ? text.attribute(.font, at: at, effectiveRange: nil) as? UIFont : area.font
      }
      let inset = area.textContainerInset
      return box?.offsetBy(dx: inset.left, dy: inset.top)
    }
  }

  private func lineFrame(_ field: any TextInputView, _ range: NSRange) -> CGRect? {
    let first = field.beginningOfDocument
    guard let start = field.position(from: first, offset: range.location),
      let end = field.position(from: start, offset: range.length),
      let span = field.textRange(from: start, to: end)
    else { return nil }
    var box = CGRect.null
    if range.length == 0 {
      box = field.caretRect(for: start)
      box.size.width = 0
    } else {
      for part in field.selectionRects(for: span) where part.rect.width > 0 {
        box = box.union(part.rect)
      }
    }
    guard !box.isNull, !box.isInfinite else { return nil }
    guard let font = (field as? UITextField)?.font,
      range.length == 0 || box.height > font.lineHeight
    else { return box }
    let height = font.ascender - font.descender
    return CGRect(x: box.minX, y: box.midY - height / 2, width: box.width, height: height)
  }
}
