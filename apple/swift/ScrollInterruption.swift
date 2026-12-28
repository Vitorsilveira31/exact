import UIKit

// A scroll view without listeners still yields to gestures during a reveal.
extension SessionView: UIScrollViewDelegate {
  func scrollViewWillBeginDragging(_ scroll: UIScrollView) {
    interruptEndReveal(scroll)
    endRevealTravel(scroll)
    beginSnapDrag(self, scroll)
  }

  func scrollViewShouldScrollToTop(_ scroll: UIScrollView) -> Bool {
    interruptEndReveal(scroll)
    endRevealTravel(scroll)
    return true
  }
}

private func beginSnapDrag(_: some UIView, _: UIScrollView) {}
private func interruptEndReveal(_: some UIScrollView) {}
