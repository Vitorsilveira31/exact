import UIKit

class ResizeScroll: ResizeScrollBase {
  private var followsEnd: Bool {
    guard window != nil, !isHidden, !isTracking, !isDragging, !isDecelerating,
      !endRevealActive(self), UIView.inheritedAnimationDuration == 0,
      !UIAccessibility.isReduceMotionEnabled
    else { return false }
    if #available(iOS 17.4, *), isScrollAnimating { return false }
    let inset = adjustedContentInset
    let end = contentSize.height + inset.bottom - bounds.height
    return end > -inset.top && abs(contentOffset.y - end) <= 1
  }

  override var frame: CGRect {
    get { super.frame }
    set {
      let old = super.frame
      if old != newValue { EndResize.take(self) }
      guard old.height != newValue.height, old.width == newValue.width,
        old.minY == newValue.minY, followsEnd
      else {
        super.frame = newValue
        return
      }
      let from = contentOffset
      super.frame = newValue
      if old.height > newValue.height && contentOffset == from {
        _ = EndResize(self, distance: old.height - newValue.height)
      } else if contentOffset != from {
        var owner = superview
        while let view = owner, !(view is SessionView) { owner = view.superview }
        EndResize.ease(self, from: from, owner: owner as? SessionView)
      }
    }
  }
}

// UIKit clamps a growing port in the frame setter. A shrinking port can stay at its old
// offset until the app answers the resize. Only that second case needs a pending distance.
@MainActor private final class EndResize {
  private static let key = unsafeBitCast(EndResize.self, to: UnsafeRawPointer.self)
  private static let duration = 0.25
  private let expires = CACurrentMediaTime() + duration
  private let distance: CGFloat

  init(_ scroll: UIScrollView, distance: CGFloat) {
    self.distance = distance
    objc_setAssociatedObject(scroll, Self.key, self, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  @discardableResult static func take(_ scroll: UIScrollView) -> EndResize? {
    guard let pending = objc_getAssociatedObject(scroll, key) as? EndResize else { return nil }
    objc_setAssociatedObject(scroll, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return pending
  }

  func join(_ scroll: UIScrollView, from: CGPoint, owner: SessionView) {
    let delta = scroll.contentOffset.y - from.y
    guard CACurrentMediaTime() < expires, delta > 0, delta <= distance + 1,
      !scroll.isTracking, !scroll.isDragging, !scroll.isDecelerating,
      !UIAccessibility.isReduceMotionEnabled
    else { return }
    Self.ease(scroll, from: from, owner: owner)
  }

  static func ease(_ scroll: UIScrollView, from: CGPoint, owner: SessionView?) {
    let layer = scroll.layer
    let to = scroll.contentOffset
    guard from.x == to.x, from.y != to.y else { return }
    let shown =
      layer.animation(forKey: revealTravel) == nil
      ? from.y : layer.presentation()?.bounds.origin.y ?? from.y
    let travel = CABasicAnimation()
    travel.isAdditive = true
    travel.duration = duration
    travel.timingFunction = CAMediaTimingFunction(name: .easeInEaseOut)
    showRevealTravel(scroll, travel, from: CGPoint(x: 0, y: shown - to.y), owner: owner)
  }
}

@MainActor func discardRevealTravel(_ view: UIView) {
  guard let scroll = view as? UIScrollView else { return }
  EndResize.take(scroll)
  scroll.layer.removeAnimation(forKey: revealTravel)
}

@MainActor func clearEndResize(_ scroll: UIScrollView) {
  EndResize.take(scroll)
}

@MainActor func joinEndResize(_ scroll: UIScrollView, from: CGPoint, owner: SessionView) {
  EndResize.take(scroll)?.join(scroll, from: from, owner: owner)
}
