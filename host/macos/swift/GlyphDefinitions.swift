import AppKit

extension MacGlyphTextView {
  /// Whether `term` is in sight here and its definition shows. Nil if this text does not have it.
  func define(_ term: String) -> Bool? {
    guard let session = host?.session, let found = macTermRange(sourceText, term),
      let range = Range(found, in: sourceText)
    else { return nil }
    let start = sourceText.utf8.distance(from: sourceText.startIndex, to: range.lowerBound)
    let end = start + sourceText[range].utf8.count
    for line in decodedLines {
      let run = line.runs.first {
        zip($0.sourceStarts, $0.sourceEnds).contains { $0 <= start && start < $1 }
      }
      guard let run, let face = macTier2FontRef(session, run.faceIndex, run.sizeBits) else {
        continue
      }
      var left = CGFloat.infinity
      line.visitSpans { if $0.start < end && start < $0.end { left = min(left, $0.left) } }
      let at = CGPoint(x: left, y: line.originY + line.baseline)
      guard visibleContentBounds.contains(at) else { return false }
      let font = Unmanaged<CTFont>.fromOpaque(face).takeUnretainedValue()
      let word = NSAttributedString(string: String(sourceText[range]), attributes: [.font: font])
      showDefinition(for: word, at: at)
      return true
    }
    return false
  }
}
