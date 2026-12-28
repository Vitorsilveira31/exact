import CoreGraphics

extension Snapshot {
  /// Visits the texts that a shaped paragraph shows, each with its UTF-8 range in the paragraph.
  func visitGlyphTexts(_ id: UInt32, _ visit: (UInt32, Range<Int>) -> Void) {
    var offset = 0
    var stack = Array(children(id).reversed())
    while let child = stack.popLast() {
      guard node(child)?.kind == SceneKind.text.rawValue, !displayNone(child) else { continue }
      let length = text(child).utf8.count
      // A live time shows its own text and keeps the children that it falls back to.
      if length == 0 {
        stack.append(contentsOf: children(child).reversed())
      } else {
        visit(child, offset..<offset + length)
        offset += length
      }
    }
  }

  /// Where a shaped paragraph draws the words of each control inside it.
  func glyphControls(_ id: UInt32, _ document: ExglWire.DecodedDocument) -> [(CGRect, UInt32)] {
    var words: [(CGRect, UInt32)] = []
    visitGlyphTexts(id) { child, bytes in
      // The words can be in a styled element inside the control.
      let owners = sequence(first: child) { UInt32(exactly: self.parent($0)) }.prefix { $0 != id }
      let presses = owners.first { (node($0)?.flags ?? 0) & SceneFlag.pressable != 0 }
      guard let control = presses else { return }
      words += document.selectionRects(for: bytes).map { ($0, control) }
    }
    return words
  }
}

extension [ExglWire.Ink] {
  /// Neighbours in the same colours stay one part, so an underline runs through them.
  mutating func add(_ bytes: Range<Int>, _ light: UInt32, _ dark: UInt32) {
    var start = bytes.lowerBound
    if let last, last.bytes.upperBound == start, (last.light, last.dark) == (light, dark) {
      start = last.bytes.lowerBound
      removeLast()
    }
    append(.init(bytes: start..<bytes.upperBound, light: light, dark: dark))
  }
}
