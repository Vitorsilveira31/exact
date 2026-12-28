import UIKit

extension ScrollPositionWrites {
  @MainActor func apply(to host: SessionView) {
    for row in writes {
      guard let scroll = host.views[row.node] as? UIScrollView else { continue }
      let inset = scroll.adjustedContentInset
      let range = CGRect(
        x: -inset.left, y: -inset.top,
        width: max(0, scroll.contentSize.width - scroll.bounds.width + inset.left + inset.right),
        height: max(0, scroll.contentSize.height - scroll.bounds.height + inset.top + inset.bottom))
      let target = row.target(
        from: scroll.contentOffset, in: range, leftward: scrollsLeft(host, row.node))
      let animated = row.smooth && !UIAccessibility.isReduceMotionEnabled
      if target != scroll.contentOffset {
        endRevealTravel(scroll)
        // The applier suppresses implicit animations for the rest of the revision.
        let enable = animated && !UIView.areAnimationsEnabled
        if enable { UIView.setAnimationsEnabled(true) }
        let start = scroll.contentOffset
        scroll.setContentOffset(target, animated: animated)
        swipeOffsetWritten(host, scroll, animated ? target : scroll.contentOffset)
        if !animated && start != scroll.contentOffset {
          reportDirectOffset(host, scroll, start)
        }
        if enable { UIView.setAnimationsEnabled(false) }
      }
      #if SCROLL && VIEWPORT
        host.acceptScrollPosition(
          scroll, id: row.node, axes: row.requestedAxes, destination: animated ? target : nil)
      #endif
    }
  }
}

private func endRevealTravel(_: some UIScrollView) {}

private func swipeOffsetWritten<T>(_: T, _: UIScrollView, _: CGPoint) {}
private func reportDirectOffset<T>(_: T, _: UIScrollView, _: CGPoint) {}
