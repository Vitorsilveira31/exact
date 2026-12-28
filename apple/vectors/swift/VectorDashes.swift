// Dashes that change, or follow an outline that does. Core Animation cuts them
// on the layer of the shape, so a new list or offset draws no new geometry.
import QuartzCore

/// The outline and the dash list in the text of a scene row with a bound list. The search starts
/// at the end, because an outline can be long.
func outlineAndDashes(_ text: String) -> (String, String) {
  guard let end = text.utf8.lastIndex(of: UInt8(ascii: ";")) else { return (text, "") }
  return (String(text[..<end]), String(text[text.utf8.index(after: end)...]))
}

extension VectorShape {
  mutating func setDashes(_ list: String) {
    dashes = list.split(separator: " ").compactMap { Double($0).map { CGFloat($0) } }
  }

  /// The offset in dash units. A whole number of periods changes no pixel, so
  /// a large offset keeps its precision without them.
  func phase(_ offset: CGFloat) -> CGFloat {
    guard offset.isFinite else { return 0 }
    let period = dashes.reduce(0, +)
    return abs(offset) <= runtimeMaxCoord || period <= 0
      ? offset : offset.truncatingRemainder(dividingBy: period)
  }
}

extension VectorNode {
  var dashed: Bool { shape?.live == true }

  /// Core Animation measures dashes along a coarse flattening of the path. The
  /// layer holds an outline 64 times its size, as the record cuts static
  /// dashes, and its transform takes the factor back.
  var reduced: CGAffineTransform {
    CGAffineTransform(scaleX: 1 / dashScale, y: 1 / dashScale)
      .concatenating(transform ?? .identity)
  }
}

extension CGPath {
  var enlarged: CGPath? {
    var up = CGAffineTransform(scaleX: dashScale, y: dashScale)
    return copy(using: &up)
  }

  /// The length of all subpaths together, closing lines included.
  var length: CGFloat {
    func line(_ a: CGPoint, _ b: CGPoint) -> CGFloat { hypot(b.x - a.x, b.y - a.y) }
    func middle(_ a: CGPoint, _ b: CGPoint) -> CGPoint {
      CGPoint(x: (a.x + b.x) / 2, y: (a.y + b.y) / 2)
    }
    func curve(_ a: CGPoint, _ b: CGPoint, _ c: CGPoint, _ d: CGPoint, _ depth: Int) -> CGFloat {
      let (chord, sides) = (line(a, d), line(a, b) + line(b, c) + line(c, d))
      if depth == 0 || sides - chord <= sides / 1000 { return (chord + sides) / 2 }
      let (ab, bc, cd) = (middle(a, b), middle(b, c), middle(c, d))
      let (left, right) = (middle(ab, bc), middle(bc, cd))
      let centre = middle(left, right)
      return curve(a, ab, left, centre, depth - 1) + curve(centre, right, cd, d, depth - 1)
    }
    var (total, at, start) = (CGFloat(0), CGPoint.zero, CGPoint.zero)
    // A record has no quadratic segments.
    applyWithBlock { element in
      let p = element.pointee.points
      switch element.pointee.type {
      case .moveToPoint: (at, start) = (p[0], p[0])
      case .addLineToPoint:
        total += line(at, p[0])
        at = p[0]
      case .addCurveToPoint:
        total += curve(at, p[0], p[1], p[2], 16)
        at = p[2]
      default:
        total += line(at, start)
        at = start
      }
    }
    return total
  }
}

extension CAShapeLayer {
  /// One dash unit in the units of the layer: a user unit, or with `pathLength`
  /// a share of the outline.
  private(set) var dashUnit: CGFloat {
    get { value(forKey: "exactDashUnit") as? CGFloat ?? dashScale }
    set { setValue(newValue, forKey: "exactDashUnit") }
  }

  /// The length of the outline in user units.
  private var outlineLength: CGFloat {
    get { value(forKey: "exactOutlineLength") as? CGFloat ?? 0 }
    set { setValue(newValue, forKey: "exactOutlineLength") }
  }

  /// Measures an outline and cuts the dashes of a shape along it.
  func dash(_ s: VectorShape, along outline: CGPath) {
    guard s.live else {
      lineDashPattern = nil
      return
    }
    lineWidth = s.width * dashScale
    let length = outline.length
    outlineLength = length
    path = outline.enlarged
    // The margin keeps rounding from starting the next dash at the very end of the outline.
    let share = length > 0 ? s.pathLength.map { length * 1.00001 / $0 } : nil
    dashUnit = dashScale * (share ?? 1)
    setDashes(s)
  }

  /// Cuts the dashes of a shape along the outline that the layer has. A stroke
  /// of too many is solid, and the log says so once.
  func setDashes(_ s: VectorShape) {
    // A stroke whose dashes have no length is solid (SVG 2 §13.5.4).
    let solid = s.dashes.isEmpty || s.pathLength != nil && outlineLength == 0
    let periods = solid ? 0 : (s.pathLength ?? outlineLength) / s.dashes.reduce(0, +)
    let count = periods * CGFloat(s.dashes.count)
    let cut = count <= maxComputedDashes
    if !cut, value(forKey: "exactDashesReported") == nil {
      setValue(true, forKey: "exactDashesReported")
      NSLog(
        "Exact: an SVG stroke is drawn solid: its %.0f dashes and gaps are more than 1000. Use a longer stroke-dasharray.",
        count)
    }
    lineDashPattern =
      solid || !cut ? nil : s.dashes.map { NSNumber(value: Double($0 * dashUnit)) }
    lineDashPhase = s.phase(s.dashOffset) * dashUnit
  }
}
