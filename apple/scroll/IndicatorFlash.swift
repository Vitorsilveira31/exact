import UIKit

@MainActor func flashIndicators(_ host: SessionView, _ id: UInt32) {
  guard let scene = host.snapshot, let node = scene.node(id),
    node.flags & SceneFlag.scrolls != 0, !scene.inert(id),
    let scroll = host.views[id] as? UIScrollView, scroll.window != nil,
    !scroll.bounds.isEmpty
  else { return }
  var ancestor: UIView? = scroll
  while let view = ancestor {
    if view.isHidden || view.alpha == 0 { return }
    ancestor = view.superview
  }
  let inset = scroll.adjustedContentInset
  let size = scroll.contentSize
  if scroll.showsVerticalScrollIndicator
    && size.height + inset.top + inset.bottom > scroll.bounds.height
    || scroll.showsHorizontalScrollIndicator
      && size.width + inset.left + inset.right > scroll.bounds.width
  {
    scroll.flashScrollIndicators()
  }
}
