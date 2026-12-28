import UIKit

@MainActor
func measureTile(_ host: SessionView, _ id: UInt32, _ out: UnsafeMutablePointer<Double>) -> Bool? {
  guard let row: ExactSceneReorder = host.snapshot?.row(id, .reorder), row.role == 1 else {
    return nil
  }
  return host.measureReorderRow(id, out)
}

@MainActor
private func tileGrid(_ host: SessionView, _ id: UInt32) -> Bool {
  guard let list: ExactSceneReorder = host.snapshot?.row(id, .reorder) else { return false }
  return list.flags & 4 != 0
}

@MainActor
func tileScroller(_ host: SessionView, _ id: UInt32) -> UIScrollView? {
  guard tileGrid(host, id) else { return nil }
  var view = host.views[id]
  while let current = view {
    if let scroll = current as? UIScrollView, scroll.isScrollEnabled {
      let inset = scroll.adjustedContentInset
      if scroll.contentSize.height + inset.top + inset.bottom > scroll.bounds.height {
        return scroll
      }
    }
    view = current.superview
  }
  return nil
}

@MainActor
func tileAction(_ host: SessionView, _ id: UInt32?, _ kind: UInt32) -> (String, String)? {
  guard let id, tileGrid(host, id) else { return nil }
  return kind == 0 ? ("Move earlier", "Moved earlier") : ("Move later", "Moved later")
}
