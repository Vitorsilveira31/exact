import CoreGraphics

/// The box of a part of an inline element. Its edges are the one at the smallest y, the right, the
/// one at the largest y and the left.
struct PillShape {
  let rect: CGRect
  /// The radius of the corners at each end.
  let left: CGFloat, right: CGFloat
  let widths: [CGFloat], colors: [CGColor]

  func draw(_ fill: CGColor, in context: CGContext) {
    let outer = Self.path(rect, left, right)
    context.setFillColor(fill)
    context.addPath(outer)
    context.fillPath()
    guard widths.contains(where: { $0 > 0 }) else { return }
    let inner = CGRect(
      x: rect.minX + widths[3], y: rect.minY + widths[0],
      width: max(0, rect.width - widths[3] - widths[1]),
      height: max(0, rect.height - widths[0] - widths[2]))
    context.saveGState()
    context.addPath(outer)
    context.addPath(Self.path(inner, max(0, left - widths[3]), max(0, right - widths[1])))
    context.clip(using: .evenOdd)
    // Two edges share a corner along its diagonal. An edge without a neighbor goes to the end.
    let depth = min(max(widths.max() ?? 0, left, right), rect.width / 2, rect.height / 2)
    let ends = widths.map { $0 > 0 ? depth : 0 }
    let (outside, inside) = (
      Self.corners(rect),
      Self.corners(
        CGRect(
          x: rect.minX + ends[3], y: rect.minY + ends[0], width: rect.width - ends[3] - ends[1],
          height: rect.height - ends[0] - ends[2]))
    )
    context.setShouldAntialias(false)
    for i in 0..<4 where widths[i] > 0 {
      context.setFillColor(colors[i])
      context.addLines(between: [outside[i], outside[(i + 1) % 4], inside[(i + 1) % 4], inside[i]])
      context.fillPath()
    }
    context.restoreGState()
  }

  private static func corners(_ rect: CGRect) -> [CGPoint] {
    [
      CGPoint(x: rect.minX, y: rect.minY), CGPoint(x: rect.maxX, y: rect.minY),
      CGPoint(x: rect.maxX, y: rect.maxY), CGPoint(x: rect.minX, y: rect.maxY),
    ]
  }

  private static func path(_ rect: CGRect, _ left: CGFloat, _ right: CGFloat) -> CGPath {
    let path = CGMutablePath()
    path.move(to: CGPoint(x: rect.midX, y: rect.minY))
    let corners = [
      (rect.maxX, rect.minY, right), (rect.maxX, rect.maxY, right),
      (rect.minX, rect.maxY, left), (rect.minX, rect.minY, left),
    ]
    for (i, (x, y, radius)) in corners.enumerated() {
      let next = corners[(i + 1) % 4]
      path.addArc(
        tangent1End: CGPoint(x: x, y: y), tangent2End: CGPoint(x: next.0, y: next.1),
        radius: radius)
    }
    path.closeSubpath()
    return path
  }
}
