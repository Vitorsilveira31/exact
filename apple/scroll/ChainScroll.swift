import UIKit

// A pinned sidebar and its page are peers. Let UIKit see the same touch on both
// native pans so it owns the drag, its velocity and all scroll delegate calls.
class ChainScroll: ChainScrollBase {
  override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
    sharePagePan(self, point, super.hitTest(point, with: event), event)
  }

  fileprivate var pageTouch: PageTouch? {
    gestureRecognizers?.first { $0 is PageTouch } as? PageTouch
  }

  override func willMove(toSuperview newSuperview: UIView?) {
    if superview != nil && superview !== newSuperview {
      resetPagePan(self)
    }
    super.willMove(toSuperview: newSuperview)
  }

  fileprivate var travel: ClosedRange<CGFloat> {
    let inset = adjustedContentInset
    let top = -inset.top
    return top...max(top, contentSize.height + inset.bottom - bounds.height)
  }

  fileprivate func canMove(_ dy: CGFloat) -> Bool {
    let tolerance = 0.5 / max(1, traitCollection.displayScale)
    return dy > 0
      ? contentOffset.y > travel.lowerBound + tolerance
      : contentOffset.y < travel.upperBound - tolerance
  }

  override func gestureRecognizerShouldBegin(_ gesture: UIGestureRecognizer) -> Bool {
    // Over a control UIKit can ask only the pan's owner, skipping the view that borrowed it.
    let pan = panGestureRecognizer
    guard gesture === pan, let side = pan.view as? ChainScroll, let page = side.pageTouch?.page
    else { return super.gestureRecognizerShouldBegin(gesture) }
    let delta = pan.translation(in: nil)
    let direction = delta == .zero ? pan.velocity(in: nil) : delta
    let outward =
      abs(direction.y) > abs(direction.x) && !side.canMove(direction.y)
      && page.canMove(direction.y) && (direction.y < 0 || side.refreshControl == nil)
    let owner = outward ? page : side
    return self === owner && super.gestureRecognizerShouldBegin(gesture)
  }
}

@MainActor func resetPagePan(_ scroll: UIScrollView) {
  (scroll.panGestureRecognizer.view as? ChainScroll)?.pageTouch?.detach()
}

@MainActor func sharePagePan(
  _ side: ChainScroll, _ point: CGPoint, _ hit: UIView?, _ event: UIEvent?
) -> UIView? {
  guard event?.type == .touches, let hit else { return hit }
  if let borrower = side.panGestureRecognizer.view as? ChainScroll, borrower !== side {
    guard !side.isDragging else { return hit }
    // Scene hit testing also visits the page under a sidebar to look for controls.
    let path = sequence(first: hit, next: \.superview).prefix { $0 !== side }
    if !borrower.bounds.contains(side.convert(point, to: borrower))
      || path.contains(where: { $0 is UIControl })
    {
      borrower.pageTouch?.detach()
    }
    return hit
  }
  guard side.isScrollEnabled, side.panGestureRecognizer.isEnabled,
    side.traitCollection.horizontalSizeClass == .regular,
    let row = side.superview, !(row is UIScrollView), side.bounds.width * 2 < row.bounds.width,
    side.maximumZoomScale == 1, !side.isDragging, !side.isDecelerating,
    !side.canMove(-1) || !side.canMove(1), side.pageTouch == nil,
    sequence(first: hit, next: \.superview).first(where: { $0 is UIScrollView }) === side
  else { return hit }
  let pixel = 1 / max(1, side.traitCollection.displayScale)
  func matches(_ a: CGFloat, _ b: CGFloat) -> Bool {
    abs(a - b) <= pixel + max(a.ulp, b.ulp)
  }
  let bounds = row.bounds
  func fullHeight(_ frame: CGRect) -> Bool {
    matches(frame.minY, bounds.minY) && matches(frame.maxY, bounds.maxY)
  }
  let left = matches(side.frame.minX, bounds.minX)
  guard fullHeight(side.frame), left || matches(side.frame.maxX, bounds.maxX) else { return hit }
  var target: ChainScroll?
  for case let page as ChainScroll in row.subviews where page !== side {
    let frame = page.frame
    guard fullHeight(frame),
      matches(frame.minX, bounds.minX) || (left && matches(frame.minX, side.frame.maxX)),
      matches(frame.maxX, bounds.maxX) || (!left && matches(frame.maxX, side.frame.minX)),
      !page.isHidden, page.alpha > 0.01,
      page.isUserInteractionEnabled, page.isScrollEnabled, page.panGestureRecognizer.isEnabled,
      page.maximumZoomScale == 1, !page.isTracking, !page.isDragging, !page.isDecelerating,
      page.travel.lowerBound < page.travel.upperBound, page.panGestureRecognizer.view === page
    else { continue }
    guard target == nil else { return hit }
    target = page
  }
  if let target {
    let touch = PageTouch(target: nil, action: nil)
    touch.page = target
    touch.cancelsTouchesInView = false
    touch.delaysTouchesEnded = false
    side.addGestureRecognizer(touch)
    side.addGestureRecognizer(target.panGestureRecognizer)
    touch.returnWhenIdle()
  }
  return hit
}

// Hit testing can visit the sidebar even when a control in front wins the touch.
private final class PageTouch: UIGestureRecognizer {
  weak var page: ChainScroll?
  override func canPrevent(_ other: UIGestureRecognizer) -> Bool { false }
  override func canBePrevented(by other: UIGestureRecognizer) -> Bool { false }
  override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent) {
    if event.touches(for: self)?.isSubset(of: touches) ?? true { state = .failed }
  }
  override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent) {
    state = .failed
    detach()
  }
  override func reset() {
    super.reset()
    returnWhenIdle()
  }
  func returnWhenIdle() {
    DispatchQueue.main.async { [weak self] in
      if let self, numberOfTouches == 0 { detach() }
    }
  }

  func detach() {
    guard let view else { return }
    if let page, page.panGestureRecognizer.view === view {
      page.addGestureRecognizer(page.panGestureRecognizer)
    }
    view.removeGestureRecognizer(self)
  }
}
