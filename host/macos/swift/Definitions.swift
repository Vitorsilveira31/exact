import AppKit

/// Where `term` is in a text, as a whole word if it is one.
func macTermRange(_ text: String, _ term: String) -> NSRange? {
  let word = "\\b\(NSRegularExpression.escapedPattern(for: term))\\b"
  let text = text as NSString
  for range in [
    text.range(of: word, options: [.regularExpression, .caseInsensitive]),
    text.range(of: term, options: .caseInsensitive),
  ] where range.length > 0 {
    return range
  }
  return nil
}

extension SceneTextView {
  /// Whether `term` is in sight here and its definition shows. Nil if this text does not have it.
  fileprivate func define(_ term: String) -> Bool? {
    if let reader = MacParagraph.reader(self) {
      guard let range = macTermRange(reader.string, term) else { return nil }
      let screen = reader.firstRect(forCharacterRange: range, actualRange: nil)
      let box = reader.window.map { reader.convert($0.convertFromScreen(screen), from: nil) }
      guard let box, reader.visibleContentBounds.intersects(box) else { return false }
      reader.showDefinition(for: nil, range: range, options: nil, baselineOriginProvider: nil)
      return true
    }
    guard let label else { return nil }
    let source = readerText(label)
    guard let range = macTermRange(source.string, term) else { return nil }
    let (lines, origins) = textLines(label, source)
    for (line, origin) in zip(lines, origins) {
      let drawn = CTLineGetStringRange(line)
      guard range.location < drawn.location + drawn.length else { continue }
      // A word from right to left has its first letter at its right end.
      let ends = [range.location, NSMaxRange(range)].map {
        CTLineGetOffsetForStringIndex(line, $0, nil)
      }
      let at = CGPoint(x: origin.x + ends.min()!, y: origin.y)
      guard visibleContentBounds.contains(at) else { return false }
      showDefinition(for: source.attributedSubstring(from: range), at: at)
      return true
    }
    return false
  }
}

extension SessionView {
  /// Shows what the system dictionary has for `term` over that word in an element's text. An
  /// element without the word, or a button whose title AppKit draws, shows it over its middle.
  /// Nothing shows for an element that has gone, or if the element or its word is out of sight.
  func define(_ term: String, _ node: UInt32, _ mount: UInt32) -> Bool {
    guard snapshot?.node(node)?.generation == mount, let element = mountedMacView(self, node),
      !element.isHiddenOrHasHiddenAncestor, !element.visibleContentBounds.isEmpty
    else { return false }
    var rest: [NSView] = [element]
    var hidden = false
    while let view = rest.popLast() {
      switch (view as? SceneTextView)?.define(term) ?? macGlyphDefinition(view, term) {
      case true?: return true
      case false?: hidden = true
      case nil: rest += view.subviews.reversed()
      }
    }
    guard !hidden else { return false }
    let box = element.visibleContentBounds
    let font = NSFont.systemFont(ofSize: NSFont.systemFontSize)
    let word = NSAttributedString(string: term, attributes: [.font: font])
    let y = element.isFlipped ? box.midY + font.capHeight / 2 : box.midY - font.capHeight / 2
    element.showDefinition(for: word, at: CGPoint(x: box.midX - word.size().width / 2, y: y))
    return true
  }
}
