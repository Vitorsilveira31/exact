import AppKit

/// The cluster whose advance covers `x`, in the offsets that the line has of `text`. Core Text
/// gives both edges of each cluster, also where directions mix, and none of an ellipsis.
private func cluster(in line: CTLine, of text: NSString, at x: CGFloat) -> NSRange? {
  var (leading, trailing): ([Int: CGFloat], [Int: CGFloat]) = ([:], [:])
  CTLineEnumerateCaretOffsets(line) { offset, index, isLeading, _ in
    if isLeading { leading[index] = offset } else { trailing[index] = offset }
  }
  let range = CTLineGetStringRange(line)
  var (at, end) = (range.location, range.location + range.length)
  // The space at which a line wraps hangs past the line's end.
  if at < end, end < text.length, text.character(at: end - 1) == 32 { end -= 1 }
  while at < end {
    let cluster = text.rangeOfComposedCharacterSequence(at: at)
    at = NSMaxRange(cluster)
    guard let a = leading[cluster.location], let b = trailing[at - 1] else { continue }
    if min(a, b) <= x, x < max(a, b) { return cluster }
  }
  return nil
}

extension SceneTextView {
  fileprivate func character(at point: CGPoint) -> NSRange? {
    guard let label else { return nil }
    let source = readerText(label)
    let text = source.string as NSString
    let (lines, origins) = textLines(label, source)
    for (i, origin) in origins.enumerated() {
      let metrics = macLineMetrics(lines[i], label.lineHeight)
      let y = point.y - origin.y + metrics.baseline
      guard y >= 0, y < metrics.height else { continue }
      let rect = label.contentRect(bounds)
      if label.insetSize != .zero, point.x < rect.minX || point.x >= rect.maxX { return nil }
      let hidden = lines.count > origins.count || metrics.width > rect.width
      guard label.ellipsis, i == origins.count - 1, hidden else {
        return cluster(in: lines[i], of: text, at: point.x - origin.x)
      }
      // The drawn last line goes on to the ellipsis, where the frame's own line wraps.
      let start = CTLineGetStringRange(lines[i]).location
      let end =
        label.cutsMiddle
        ? text.length : macTruncationEnd(lines, from: i, width: rect.width, text: text)
      let tail = source.attributedSubstring(from: NSRange(location: start, length: end - start))
      let token = NSAttributedString(
        string: "\u{2026}", attributes: source.attributes(at: start, effectiveRange: nil))
      guard
        let line = CTLineCreateTruncatedLine(
          CTLineCreateWithAttributedString(tail), rect.width, label.cutsMiddle ? .middle : .end,
          CTLineCreateWithAttributedString(token))
      else { return nil }
      let room = rect.width - metrics.width + CTLineGetTrailingWhitespaceWidth(lines[i])
      let flush = room > 0 ? min(1, max(0, (origin.x - rect.minX) / room)) : 0
      let x = rect.minX + CTLineGetPenOffsetForFlush(line, flush, rect.width)
      let found = cluster(in: line, of: tail.string as NSString, at: point.x - x)
      return found.map { NSRange(location: start + $0.location, length: $0.length) }
    }
    return nil
  }
}

/// The cluster that TextKit draws at `x` in a line it cuts in its middle. The first one under the
/// ellipsis has the width of the ellipsis, and the others have none.
@MainActor private func cluster(drawnIn line: NSTextLineFragment, at x: CGFloat) -> NSRange? {
  let text = line.attributedString.string as NSString
  let index = line.characterIndex(for: CGPoint(x: x, y: 0))
  guard x >= 0, x < line.typographicBounds.width, index < text.length else { return nil }
  let found = text.rangeOfComposedCharacterSequence(at: index)
  let next = NSMaxRange(found)
  guard next < text.length else { return found }
  let after = NSMaxRange(text.rangeOfComposedCharacterSequence(at: next))
  let hidden =
    line.locationForCharacter(at: next).x == line.locationForCharacter(at: after).x
  return hidden ? nil : found
}

extension NSTextView {
  fileprivate func character(at point: CGPoint) -> NSRange? {
    let origin = textContainerOrigin
    let at = CGPoint(x: point.x - origin.x, y: point.y - origin.y)
    guard let layout = textLayoutManager, let content = layout.textContentManager,
      let fragment = layout.textLayoutFragment(for: at)
    else { return nil }
    let frame = fragment.layoutFragmentFrame
    for line in fragment.textLineFragments {
      let box = line.typographicBounds.offsetBy(dx: frame.minX, dy: frame.minY)
      guard at.y >= box.minY, at.y < box.maxY else { continue }
      if macosHasMiddleEllipsis, textContainer?.lineBreakMode == .byTruncatingMiddle {
        return cluster(drawnIn: line, at: at.x - box.minX)
      }
      let source = line.attributedString
      var range = line.characterRange
      let end = NSMaxRange(range)
      // The space at which a line wraps hangs past the line's end, as in `cluster(in:of:at:)`.
      if range.length > 0, end < source.length,
        (source.string as NSString).character(at: end - 1) == 32
      {
        range.length -= 1
      }
      let text = source.attributedSubstring(from: range)
      let start =
        content.offset(
          from: content.documentRange.location, to: fragment.rangeInElement.location)
        + range.location
      let found = cluster(
        in: CTLineCreateWithAttributedString(text), of: text.string as NSString,
        at: at.x - box.minX)
      return found.map { NSRange(location: start + $0.location, length: $0.length) }
    }
    return nil
  }
}

/// A found character in the offsets of the text that the app wrote. A sign that holds room beside
/// an element is none of its characters.
private func written(_ text: NSAttributedString?, _ found: NSRange?) -> NSRange? {
  guard let text, let found else { return found }
  let range = appRange(text, found)
  return range.length > 0 ? range : nil
}

/// `ShownWords` replaces this in a build with signs or pills.
@inline(__always) private func appRange<T>(_: T, _ range: NSRange) -> NSRange { range }

@inline(__always) private func columnHit<T>(_: T, _: NSAttributedString, _: CGRect, _: CGPoint)
  -> (CTLine, CGFloat)?
{ nil }

/// The end of a pointer event's value: the character of a `text` at a window point, in the
/// offsets that `selectionchange` gives, or -1 twice where there is none.
func macCharacterRange(_ view: NSView?, _ location: NSPoint?) -> String {
  let found: NSRange? = MainActor.assumeIsolated {
    guard let location, let view else { return nil }
    guard let text = (view as? SceneLinkTextView)?.textView ?? view as? SceneTextView else {
      return macGlyphCharacter(view, view.convert(location, from: nil))
    }
    if let label = text.label, drawsColumns(label) {
      let source = text.readerText(label)
      let rect = label.contentRect(text.bounds)
      guard let (line, x) = columnHit(label, source, rect, text.convert(location, from: nil))
      else { return nil }
      return written(source, cluster(in: line, of: source.string as NSString, at: x))
    }
    if let reader = MacParagraph.reader(text) {
      return written(
        reader.textStorage, reader.character(at: reader.convert(location, from: nil)))
    }
    return written(
      text.label.map { text.readerText($0) }, text.character(at: text.convert(location, from: nil)))
  }
  let range = found ?? NSRange(location: -1, length: 0)
  return ",\(range.location),\(range.location + range.length)"
}
