import AppKit
import QuartzCore

// One shape per card. Row views may be flattened or recycled while the
// committed frames still belong to the same card.
@MainActor struct MacGroupedLines {
  private(set) var shape: CAShapeLayer?
  /// The edge of the card while the person asks for borders. It has its own layer because
  /// a card of one row has no separator.
  private(set) var outline: CAShapeLayer?
  private var setting: NSObject?

  var active: Bool { shape != nil || outline != nil }
  var bound: Bool { shape != nil || setting != nil }

  mutating func clear() {
    shape?.removeFromSuperlayer()
    outline?.removeFromSuperlayer()
    (shape, outline, setting) = (nil, nil, nil)
  }

  func paint(_ layer: CALayer, _ fill: CALayer?, _ dark: Bool) {
    if let shape {
      if shape.superlayer !== layer {
        if let fill {
          layer.insertSublayer(shape, above: fill)
        } else {
          layer.insertSublayer(shape, at: 0)
        }
      }
      shape.frame = layer.bounds
      shape.fillColor = packedNSColor(dark ? 0xffff_ff0c : 0x0000_000c).cgColor
    }
    if let outline {
      // An opaque row has a layer of its own. The screen follows the depth of this line,
      // and `CALayer.render(in:)` follows the order of the layers.
      if layer.sublayers?.last !== outline { layer.addSublayer(outline) }
      outline.frame = layer.bounds
      outline.contentsScale = layer.contentsScale
      // A section with a transparent background has no card to outline.
      outline.isHidden =
        (fill ?? layer).backgroundColor == nil && (fill as? CAShapeLayer)?.fillColor == nil
      let ink = packedNSColor(dark ? 0xffff_ff8c : 0x0000_0080).cgColor
      // A card with uneven corners is filled as a path.
      outline.path = (fill as? CAShapeLayer)?.path
      outline.strokeColor = ink
      MacBoxBorder.paintUniform(
        outline, radius: (fill ?? layer).cornerRadius, width: outline.path == nil ? 1 : 0,
        border: ink)
    }
  }

  /// Calls `changed` whenever the person turns Show Borders on or off.
  mutating func follow(_ changed: @escaping @MainActor () -> Void) {
    if setting == nil { setting = observeMacBorders(changed) }
  }

  /// Gives the card its edge or takes it away. A late call finds a recycled card unbound.
  mutating func border() {
    guard setting != nil, macShowsBorders() else {
      outline?.removeFromSuperlayer()
      outline = nil
      return
    }
    guard outline == nil else { return }
    let line = CAShapeLayer()
    MacBoxBorder.suppress(line)
    line.fillColor = nil
    line.zPosition = 1
    outline = line
  }

  /// Whether the card has a row that takes part in grouped lines.
  mutating func bind(_ card: UInt32, _ snapshot: Snapshot, _ grid: PixelGrid, _ origin: CGPoint)
    -> Bool
  {
    var grouped = false
    let path = CGMutablePath()
    var previous: CGRect?
    for id in snapshot.children(card) {
      guard let row = snapshot.node(id), row.frame.width > 0, row.frame.height > 0 else { continue }
      guard let site: ExactSceneSite = snapshot.row(id, .site), site.grouped_edges & 1 != 0
      else {
        previous = nil
        continue
      }
      grouped = true
      if let previous, site.grouped_edges & 2 == 0 {
        path.addRect(previous)
      }
      previous = nil
      guard site.grouped_edges & 4 == 0, !snapshot.hiddenByAuthor(id) else { continue }
      let frame = row.frame
      var (left, right) = (macGroupedLineInset, macGroupedLineInset)
      if let title = groupedTitle(snapshot, id, width: frame.width) {
        if title.node.flags & SceneFlag.layoutRtl != 0 {
          right = frame.width - title.maxX
        } else {
          left = title.minX
        }
      }
      let x = grid.snap(origin.x + frame.minX + left) - grid.snap(origin.x)
      let end = grid.snap(origin.x + frame.maxX - right) - grid.snap(origin.x)
      if end > x {
        let y = grid.snap(origin.y + frame.maxY) - grid.snap(origin.y)
        previous = CGRect(x: x, y: y, width: end - x, height: 1)
      }
    }
    if path.isEmpty {
      shape?.removeFromSuperlayer()
      shape = nil
      return grouped
    }
    let layer = shape ?? CAShapeLayer()
    MacBoxBorder.suppress(layer)
    layer.contentsScale = grid.scale
    layer.path = path
    shape = layer
    return true
  }
}

/// Artwork that changes its width moves the title in its row and leaves the row alone. A border
/// that only hides a line changes no box and no paint, so its row is in `sites` alone.
@MainActor func applyMacGroupedLines(
  _ host: SessionView, _ snapshot: Snapshot, _ ids: [UInt32],
  _ sites: some Sequence<ExactSceneSite>
) {
  func marked(_ id: UInt32) -> Bool {
    let site: ExactSceneSite? = snapshot.row(id, .site)
    return (site?.grouped_edges ?? 0) & 1 != 0
  }
  var cards = Set<UInt32>()
  var seen = Set<UInt32>()
  func changed(_ id: UInt32) {
    var at = id
    while seen.insert(at).inserted, let parent = UInt32(exactly: snapshot.parent(at)) {
      if marked(at) { cards.insert(parent) }
      at = parent
    }
  }
  for site in sites { changed(site.node) }
  for id in ids {
    changed(id)
    if let box = host.views[id] as? SceneBoxView,
      box.groupedLines.bound || snapshot.firstChild(id).map(marked) == true
    {
      cards.insert(id)
    }
  }
  for id in cards {
    guard let box = host.views[id] as? SceneBoxView else { continue }
    let (_, _, origin, grid) = host.placement(id, in: snapshot)
    if box.groupedLines.bind(id, snapshot, grid, origin) {
      box.groupedLines.follow { [weak box] in
        box?.groupedLines.border()
        box?.needsDisplay = true
      }
      box.groupedLines.border()
    } else {
      box.groupedLines.clear()
    }
    box.needsDisplay = true
  }
}
