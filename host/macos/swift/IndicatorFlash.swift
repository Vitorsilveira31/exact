@MainActor func flashIndicators(_ host: SessionView, _ id: UInt32) {
  guard let scene = host.snapshot, scene.node(id) != nil, !scene.inert(id),
    let scroll = host.views[id] as? SceneScrollView, !scroll.isHiddenOrHasHiddenAncestor,
    !scroll.bounds.isEmpty, let window = scroll.window, window === macInputWindow(host)
  else { return }
  scroll.layoutSubtreeIfNeeded()
  let range = scroll.contentView.scrollRange
  if scroll.hasVerticalScroller && range.height > 0
    || scroll.hasHorizontalScroller && range.width > 0
  {
    scroll.flashScrollers()
  }
}
