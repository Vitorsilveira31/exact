import UIKit

/// The background and the border of an inline element, which the runs inside it carry.
final class InlinePill: NSObject {
  let id: UInt32
  let color: UIColor
  let radius: CGFloat
  /// The top, right, bottom and left edges.
  let widths: [CGFloat], edges: [UIColor]

  init(_ id: UInt32, _ color: UIColor, radius: CGFloat, widths: [CGFloat], edges: [UIColor]) {
    (self.id, self.color, self.radius) = (id, color, radius)
    (self.widths, self.edges) = (widths, edges)
  }

  override var hash: Int { Int(id) }
  // Equal neighbours form one range of the paragraph, and a label keeps an equal paragraph.
  override func isEqual(_ object: Any?) -> Bool {
    guard let other = object as? InlinePill else { return false }
    return id == other.id && radius == other.radius && color == other.color
      && widths == other.widths && edges == other.edges
  }
}

#if APPEARANCE
  @MainActor func inlinePill(
    _ host: SessionView, _ snapshot: Snapshot, _ id: UInt32, in outer: NSObject?
  ) -> NSObject? {
    guard let p: ExactScenePaint = snapshot.row(id, .paint) else { return outer }
    let color = host.packedColour(p.background_light, p.background_dark)
    let widths = [p.top, p.right, p.bottom, p.left].map { CGFloat(max(0, $0)) }
    guard color.cgColor.alpha > 0 || widths.contains(where: { $0 > 0 }) else { return outer }
    let edges = [
      (p.top_light, p.top_dark), (p.right_light, p.right_dark), (p.bottom_light, p.bottom_dark),
      (p.left_light, p.left_dark),
    ].map { host.packedColour($0.0, $0.1) }
    return InlinePill(
      id, color, radius: paintRadii(p).map { max($0.0, $0.1) }.max() ?? 0, widths: widths,
      edges: edges)
  }
#endif

/// Fills each pill around its font's ascent and descent, as CSS sizes the content area of an inline
/// box. Leading, an ellipsis and the white space at the end of a wrapped line stay clear. `offset`
/// moves the text to the pixel grid.
@MainActor func drawInlinePills(_ label: PlainTypographyLabel, _ offset: CGFloat) {
  guard let text = label.attributedText, let context = UIGraphicsGetCurrentContext()
  else { return }
  var layout: SelectionLayout?
  var parts: [(pill: InlinePill, rect: CGRect, rtl: Bool)] = []
  var ends: [UInt32: (first: Int, last: Int?)] = [:]
  text.enumerateAttribute(inlinePillKey, in: NSRange(location: 0, length: text.length)) {
    value, range, _ in
    guard let pill = value as? InlinePill else { return }
    let held = layout ?? SelectionLayout(label, text)
    layout = held
    text.enumerateAttribute(.font, in: range) { _, run, _ in
      let rtl = held.direction(run.location) == .rightToLeft
      for (i, rect) in held.rectangles(run, trimmed: true).enumerated() {
        // One element has one box in a line, as tall as its tallest run. Text in the other
        // direction can stand between two parts of it.
        if i == 0, let last = parts.last, last.pill.id == pill.id,
          abs(last.rect.midY - rect.midY) < max(last.rect.height, rect.height) / 2,
          last.rect.insetBy(dx: -0.5, dy: 0).intersects(rect)
        {
          parts[parts.count - 1].rect = last.rect.union(rect)
        } else {
          parts.append((pill, rect, rtl))
        }
        ends[pill.id, default: (parts.count - 1, nil)].last = parts.count - 1
      }
    }
    // An element that goes on after the visible text has no end to show.
    if !held.shows(NSMaxRange(range) - 1) { ends[pill.id]?.last = nil }
  }
  let scale = max(1, label.traitCollection.displayScale)
  for (i, part) in parts.enumerated() {
    // Whole pixels keep the edges sharp.
    let x = (part.rect.minX * scale).rounded()
    let y = ((part.rect.minY + offset) * scale).rounded()
    // A break or an ellipsis slices the box, so only its two ends are round and have an edge.
    let (first, last) = (ends[part.pill.id]?.first == i, ends[part.pill.id]?.last == i)
    let (left, right) = part.rtl ? (last, first) : (first, last)
    var widths = part.pill.widths
    if !left { widths[3] = 0 }
    if !right { widths[1] = 0 }
    // The border stands above and below the text, and beside its room.
    let rect = CGRect(
      x: x / scale, y: y / scale - widths[0],
      width: ((part.rect.maxX * scale).rounded() - x) / scale,
      height: (part.rect.height * scale).rounded() / scale + widths[0] + widths[2])
    let radius = min(part.pill.radius, rect.width / 2, rect.height / 2)
    PillShape(
      rect: rect, left: left ? radius : 0, right: right ? radius : 0, widths: widths,
      colors: part.pill.edges.map(\.cgColor)
    ).draw(part.pill.color.cgColor, in: context)
  }
}
