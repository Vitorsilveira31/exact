import UIKit

@MainActor struct SidebarCount {
  private weak var selected: UILabel?

  // A handwritten swipe has no policy bits. Its scroll still owns the separator.
  static func link(_ scene: Snapshot, _ row: UInt32) -> UInt32 {
    guard let node = scene.node(row), node.flags & SceneFlag.scrolls != 0 else { return row }
    func find(_ id: UInt32) -> UInt32? {
      if let _: ExactSceneHref = scene.row(id, .href) { return id }
      for child in scene.children(id) {
        if let link = find(child) { return link }
      }
      return nil
    }
    return find(row) ?? row
  }

  static func reset(_ view: UIView?) {
    guard let label = view as? UILabel, label.isHighlighted else { return }
    label.isHighlighted = false
    label.highlightedTextColor = nil
  }

  mutating func select(_ host: SessionView, _ scene: Snapshot, _ row: UInt32?) {
    guard #available(iOS 26.0, *) else { return }
    let next = row.flatMap { id in
      scene.children(id).first { child in
        guard let site: ExactSceneSite = scene.row(child, .site) else { return false }
        return site.grouped_edges & (1 << 11) != 0
      }
    }.flatMap { host.views[$0] as? UILabel }
    guard next !== selected || next?.isHighlighted == false else { return }
    Self.reset(selected)
    selected = next
    guard let next, let row, let view = host.views[row] else { return }
    let content = UIListContentConfiguration.sidebarCell().updated(for: sidebarSelectionState(view))
    next.highlightedTextColor = content.secondaryTextProperties.resolvedColor()
    next.isHighlighted = true
  }
}
