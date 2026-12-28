import UIKit

@MainActor func groupedSheetGround(_ host: SessionView, _ id: UInt32) -> UIColor? {
  guard let site: ExactSceneSite = host.snapshot?.row(id, .site), site.grouped_edges & 32 != 0
  else { return nil }
  return .systemGroupedBackground
}

// An inspector or sidebar can hand its ground back to the controller.
@MainActor func groupedColours(_ host: SessionView, _ id: UInt32, _ paint: ExactScenePaint) -> (
  UIColor?, UIColor?
) {
  guard let site: ExactSceneSite = host.snapshot?.row(id, .site) else { return (nil, nil) }
  let fill: UIColor?
  if paint.background_light == 0 && paint.background_dark == 0 {
    fill = nil
  } else if site.grouped_edges & 32 != 0 {
    fill = .systemGroupedBackground
  } else {
    fill = site.grouped_edges & 64 != 0 ? .secondarySystemGroupedBackground : nil
  }
  return (fill, site.grouped_edges & 128 != 0 ? .separator : nil)
}

// The card's background and its separator path share one coordinate system.
// Moving the scroll view or its adjusted edge never moves individual lines.
@MainActor final class GroupedLines {
  let sidebars = SidebarLists()
  private(set) var shapes: [UInt32: CAShapeLayer] = [:]

  func retire(_ id: UInt32, _ departing: Bool) {
    let old = shapes.removeValue(forKey: id)
    if !departing { old?.removeFromSuperlayer() }
  }

  func paint(_ host: SessionView, _ id: UInt32) {
    guard let shape = shapes[id] else { return }
    guard let layer = host.layers[id] ?? host.views[id]?.layer else {
      shape.removeFromSuperlayer()
      return
    }
    let owner = host.views[id] ?? host.placement(id)?.0 ?? host
    if layer !== shape.superlayer {
      layer.insertSublayer(shape, at: 0)
    }
    shape.frame = layer.bounds
    shape.contentsScale = layer.contentsScale
    shape.fillColor = UIColor.separator.resolvedColor(with: owner.traitCollection).cgColor
  }

  /// A border that only hides a line changes no box and no paint, so its row is in `sites` alone.
  func apply(
    _ host: SessionView, _ snapshot: Snapshot, _ touched: Set<UInt32>, _ ancestors: Set<UInt32>,
    _ sites: some Sequence<ExactSceneSite>
  ) {
    var cards = Set<UInt32>()
    func changed(_ id: UInt32) {
      if shapes[id] != nil { cards.insert(id) }
      if let site: ExactSceneSite = snapshot.row(id, .site), site.grouped_edges & 1 != 0,
        let card = UInt32(exactly: snapshot.parent(id))
      {
        cards.insert(card)
      }
    }
    for id in touched { changed(id) }
    for id in ancestors where !touched.contains(id) { changed(id) }
    for site in sites { changed(site.node) }
    updateSidebars(host, touched, ancestors)
    draw(host, snapshot, cards)
  }

  func draw(_ host: SessionView, _ snapshot: Snapshot, _ cards: Set<UInt32>) {
    for card in cards {
      if sidebarCard(host, card) {
        retire(card, false)
        continue
      }
      let path = CGMutablePath()
      var pending: CGRect?
      for id in snapshot.children(card) {
        guard let row = snapshot.node(id), !row.frame.isEmpty else { continue }
        guard let site: ExactSceneSite = snapshot.row(id, .site), site.grouped_edges & 1 != 0
        else {
          pending = nil
          continue
        }
        if let pending, site.grouped_edges & 2 == 0 {
          path.addRect(pending)
        }
        pending = nil
        guard site.grouped_edges & 4 == 0 else { continue }
        #if ACCESSIBILITY
          if host.accessState(id) & SceneState.hidden != 0 { continue }
        #endif
        let frame = row.frame
        let rtl = row.flags & SceneFlag.layoutRtl != 0
        let (cell, end) =
          site.grouped_edges & 8 == 0
          ? (row, groupedSeparatorEnd) : readableLine(host, snapshot, card, row, rtl)
        let lead = contentEdge(groupedCell(snapshot, cell), snapshot, rtl)
        let left = frame.minX + (rtl ? end : lead)
        let right = frame.maxX - (rtl ? lead : end)
        guard right > left else { continue }
        let line = CGRect(x: left, y: frame.maxY - 1, width: right - left, height: 1)
        pending = snapshot.pixelRect(line, in: Int64(card))
      }
      if path.isEmpty {
        retire(card, false)
        continue
      }
      let shape = shapes[card] ?? CAShapeLayer()
      suppressLayerActions(shape)
      if shape.path != path { shape.path = path }
      shapes[card] = shape
      paint(host, card)
    }
  }

  // Follow the title that the compiler marked, or else the first content box after a leading
  // symbol. Its position includes the current text size, the row's gap and any padding the author
  // supplied.
  private func contentEdge(_ row: ExactSceneNode, _ snapshot: Snapshot, _ rtl: Bool) -> CGFloat {
    if let title = groupedTitle(snapshot, row.node, width: row.frame.width) {
      return rtl ? row.frame.width - title.maxX : title.minX
    }
    for id in snapshot.children(row.node) {
      guard let child = snapshot.node(id), !child.frame.isEmpty,
        !groupedSymbol(snapshot, child)
      else { continue }
      return rtl ? row.frame.width - child.frame.maxX : child.frame.minX
    }
    return groupedSeparatorEnd
  }
}

@MainActor func paintGroupedLines(_ host: SessionView, _ id: UInt32) {
  host.groupedLines.paint(host, id)
}

@MainActor func listSymbolConfiguration(_ snapshot: Snapshot, _ id: UInt32) -> UIImage
  .SymbolConfiguration?
{
  guard let site: ExactSceneSite = snapshot.row(id, .site), site.grouped_edges & 8 != 0 else {
    return nil
  }
  return UIListContentConfiguration.cell().imageProperties.preferredSymbolConfiguration
}

@inline(__always) private func sidebarCard<T: UIView>(_: T, _: UInt32) -> Bool { false }
@inline(__always) private func updateSidebars<T: UIView>(_: T, _: Set<UInt32>, _: Set<UInt32>) {}
@inline(__always) private func groupedCell<T>(_: Snapshot, _ row: T) -> T { row }
@inline(__always) private func readableLine<T: UIView>(
  _: T, _: Snapshot, _: UInt32, _ row: ExactSceneNode, _: Bool
) -> (ExactSceneNode, CGFloat) { (row, groupedSeparatorEnd) }
