import UIKit

extension SessionView {
  func scrollPort(_ view: UIView?) -> UIScrollView? {
    guard let scroll = view as? UIScrollView, !(scroll is UITextView) else { return nil }
    return scroll
  }
  func scrollAncestor(_ id: UInt32) -> UInt32? {
    guard let snapshot else { return nil }
    var at = snapshot.parent(id)
    while at >= 0 {
      if scrollPort(views[UInt32(at)]) != nil { return UInt32(at) }
      at = snapshot.parent(at)
    }
    return nil
  }

  func readingPosition(_ extent: ExactSceneScrollExtent) -> ReadingPosition? {
    guard let scroll = scrollPort(views[extent.node]), extent.height > 0,
      CGFloat(extent.height) - 2 * scrollBorder(scroll) != scroll.contentSize.height
    else { return nil }
    return readingPosition(extent.node, resizing: false)
  }

  func preGrowScrollExtents<S: Sequence>(
    _ extents: S, frameSet: Set<UInt32>, scrolls: inout Set<UInt32>,
    resize: (UIScrollView, UInt32, CGSize) -> Void
  ) where S.Element == ExactSceneScrollExtent {
    for extent in extents {
      let id = extent.node
      scrolls.insert(id)
      // Grow before UIKit clamps to the new frame and shrink after the frame fits.
      guard frameSet.contains(id), let scroll = views[id] as? UIScrollView,
        !(scroll is UITextView), scroll.contentSize != .zero
      else { continue }
      var size = scroll.contentSize
      let edges = 2 * scrollBorder(scroll)
      size.width = max(size.width, CGFloat(extent.width) - edges)
      size.height = max(size.height, CGFloat(extent.height) - edges)
      resize(scroll, id, size)
    }
  }
  // Fit a short document to the pixel-aligned port. Authored margins
  // extend travel even when the document fits before applying them.
  func fitScrollWidth(
    _ scroll: UIScrollView, _ id: UInt32, _ width: CGFloat, _ rowWidth: Float,
    _ snapshot: Snapshot
  ) -> CGFloat? {
    guard scroll.maximumZoomScale == 1, let owner = snapshot.node(id),
      width <= owner.frame.width - 2 * scrollBorder(scroll)
    else { return nil }
    var port = scroll.bounds.width
    // A clipped axis publishes the owner's width and takes no side inset.
    if rowWidth == 0 {
      let inset = scroll.adjustedContentInset
      port -= inset.left + inset.right - appliedScrollMarginWidth(self, id)
    }
    return min(width, max(0, port))
  }
  func syncScrollExtents<S: Sequence>(
    _ scrolls: inout Set<UInt32>, removals: S, snapshot: Snapshot,
    resize: (UIScrollView, UInt32, CGSize) -> Void
  ) where S.Element == ExactSceneRemoval {
    for removal in removals where removal.table == SceneTable.scrollextent.rawValue {
      scrolls.insert(UInt32(truncatingIfNeeded: removal.key))
    }
    for id in scrolls {
      guard let scroll = views[id] as? UIScrollView, !(scroll is UITextView) else { continue }
      let scrollRow: ExactSceneScrollExtent? = snapshot.row(id, .scrollextent)
      #if REPORTS
        (scroll as? ReportingScroll)?.reportAxis = scrollRow?.report_axis ?? 0
      #endif
      applyKeyboardDismissal(scroll, scrollRow, refresh: hasRefreshControl(self, scroll))
      var size = snapshot.scrollExtent(id, inset: scrollBorder(scroll))
      size.width =
        fitScrollWidth(scroll, id, size.width, scrollRow?.width ?? 0, snapshot) ?? size.width
      // With no declared vertical travel, full-height cards and their
      // strip share one edge. Use its mounted height after pixel alignment.
      if scroll.maximumZoomScale == 1, let scrollRow, scrollRow.height == 0,
        scrollRow.width > 0, size.height != scroll.bounds.height,
        snapshot.node(id)?.frame.height == size.height + 2 * scrollBorder(scroll)
      {
        size.height = scroll.bounds.height
      }
      resize(scroll, id, size)
      #if APPEARANCE
        (scroll as? SceneScroll)?.hasFocusableChildren = scrollContainsFocusable(id, snapshot)
      #endif
    }
  }
}

#if SCROLL && VIEWPORT
  @MainActor func rememberWidthReaders(_ host: SessionView) {
    for id in host.scrollInsets.routes.keys {
      _ = host.readingPosition(id, resizing: true)
    }
  }

  @MainActor func cancelWidthReader(_ scroll: UIScrollView) {
    SessionView.ReadingPosition.saved(on: scroll)?.cancel()
  }

  @MainActor func refitScrollWidth(_ view: SessionView, _ scroll: UIScrollView, _ id: UInt32) {
    guard let snap = view.snapshot,
      (snap.row(id, .scrollextent) as ExactSceneScrollExtent?)?.width ?? 0 == 0,
      let width = view.fitScrollWidth(
        scroll, id, snap.scrollExtent(id, inset: scrollBorder(scroll)).width, 0, snap),
      scroll.contentSize.width != width
    else { return }
    scroll.contentSize.width = width
  }
#endif

private func appliedScrollMarginWidth(_: some UIView, _: UInt32) -> CGFloat { 0 }
private func hasRefreshControl(_: some UIView, _: UIScrollView) -> Bool { false }
private func scrollBorder<T>(_: T?) -> CGFloat { 0 }
