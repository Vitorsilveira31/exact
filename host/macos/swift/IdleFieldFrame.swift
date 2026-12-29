import AppKit

extension NSTextField {
  /// The cell draws the text of a field that nobody edits, where its editor would.
  fileprivate func frame(ofIdle range: NSRange) -> CGRect? {
    guard currentEditor() == nil, let cell else { return nil }
    let text = NSMutableAttributedString(attributedString: cell.attributedStringValue)
    guard NSMaxRange(range) <= text.length else { return nil }
    let font = font ?? .systemFont(ofSize: NSFont.systemFontSize)
    let line = CTLineCreateWithAttributedString(text)
    let edges = [range.location, NSMaxRange(range)].map {
      CTLineGetOffsetForStringIndex(line, $0, nil)
    }
    var room =
      (cell as? NSSearchFieldCell)?.searchTextRect(forBounds: bounds)
      ?? cell.drawingRect(forBounds: bounds)
    if isBezeled || isBordered { room = room.insetBy(dx: 2, dy: 0) }
    let free = max(0, room.width - CTLineGetTypographicBounds(line, nil, nil, nil))
    let rightToLeft = userInterfaceLayoutDirection == .rightToLeft
    let start =
      switch alignment {
      case .center: free / 2
      case .right: free
      case .natural where rightToLeft: free
      default: 0.0
      }
    return CGRect(
      x: room.minX + start + min(edges[0], edges[1]), y: room.minY,
      width: abs(edges[1] - edges[0]), height: font.ascender - font.descender)
  }
}
