import UIKit

class SnapScroll: SnapScrollBase {
  var snapDragOrigin: CGPoint?
  var snapDragStart = CGPoint.zero
  var snapSettle: (release: CGPoint, target: CGPoint)?

  // A coasting pager claims a touch before the finger shows a direction. Let its list track it too.
  @objc(gestureRecognizer:shouldRecognizeSimultaneouslyWithGestureRecognizer:)
  func sharesCoastingPan(_ pan: UIGestureRecognizer, _ other: UIGestureRecognizer) -> Bool {
    guard pan === panGestureRecognizer, let outer = other.view as? SnapScroll,
      other === outer.panGestureRecognizer, outer.isDecelerating, isDescendant(of: outer)
    else { return false }
    return gestureScrollAxes(self) == 2 && gestureScrollAxes(outer) == 1
  }

  // UIKit can admit both pans even for a sideways flick. Once the direction is known, decline
  // the list's pan without cancelling the pager's. A diagonal drag can still move both.
  override func gestureRecognizerShouldBegin(_ gesture: UIGestureRecognizer) -> Bool {
    guard super.gestureRecognizerShouldBegin(gesture) else { return false }
    guard gesture === panGestureRecognizer else { return true }
    let travel = panGestureRecognizer.translation(in: nil)
    guard abs(travel.x) > 2 * abs(travel.y) else { return true }
    var parent = superview
    while let view = parent {
      if let outer = view as? SnapScroll, outer.isDragging,
        sharesCoastingPan(gesture, outer.panGestureRecognizer)
      {
        return false
      }
      parent = view.superview
    }
    return true
  }
}

@MainActor func beginSnapDrag(_ host: SessionView, _ scroll: UIScrollView) {
  guard let view = scroll as? SnapScroll else { return }
  var origin = scroll.contentOffset
  view.snapDragStart = origin
  if view.isDecelerating, let (release, target) = view.snapSettle {
    // Count an interrupted stop once, only on axes still travelling toward it. A touch in the frame
    // of the release finds the scroller where it was released.
    func resume(_ start: CGFloat, _ now: CGFloat, _ end: CGFloat) -> CGFloat {
      (start <= now && now < end) || (end < now && now <= start) ? end : now
    }
    origin.x = resume(release.x, origin.x, target.x)
    origin.y = resume(release.y, origin.y, target.y)
  }
  view.snapSettle = nil
  view.snapDragOrigin = origin
  let id = UInt32(clamping: scroll.tag)
  let inset = scroll.adjustedContentInset
  var pages = false
  if let scene = host.snapshot, let port: ExactSceneSnapPort = scene.row(id, .snapport),
    inset.left == 0, inset.right == 0, scroll.maximumZoomScale == 1,
    scroll.contentSize.height + inset.top + inset.bottom <= scroll.bounds.height + 0.5
  {
    let credit = reorderCredit(host, id)
    pages =
      credit.left == 0 && credit.right == 0
      && scene.snapAreas.pagesByWidth(
        id, port, origin: scrollBorder(scroll), width: scroll.bounds.width,
        content: scroll.contentSize.width)
  }
  if pages != scroll.isPagingEnabled { scroll.isPagingEnabled = pages }
}

func usesSnap(_: SessionView) -> Bool { true }

/// Whether this is a pager: each stop is as wide as the view, and nothing scrolls vertically.
@MainActor func snapPagesFill(_ host: SessionView, _ id: UInt32) -> Bool {
  guard let scene = host.snapshot, let port: ExactSceneSnapPort = scene.row(id, .snapport),
    let extent: ExactSceneScrollExtent = scene.row(id, .scrollextent), let node = scene.node(id)
  else { return false }
  let size = node.frame.size
  return CGFloat(extent.height) < size.height + 0.5
    && scene.snapAreas.fillWidth(id, port, size.width - 2 * scrollBorder(host.views[id]))
}

/// The offsets that a scroller can rest at, and the part of its bounds that nothing covers.
@MainActor private func snapBox(_ host: SessionView, _ id: UInt32, _ scroll: UIScrollView)
  -> (range: CGRect, visible: CGRect)
{
  let size = scroll.bounds.size
  let inset = scroll.adjustedContentInset
  let credit = reorderCredit(host, id)
  let border = scrollBorder(scroll)
  let range = CGRect(
    x: -inset.left, y: -inset.top,
    width: max(0, scroll.contentSize.width - size.width + inset.left + inset.right),
    height: max(0, scroll.contentSize.height - size.height + inset.top + inset.bottom))
  let visible = CGRect(
    x: inset.left + credit.left + border, y: inset.top + credit.top + border,
    width: max(0, size.width - inset.left - inset.right - credit.left - credit.right),
    height: max(0, size.height - inset.top - inset.bottom - credit.top - credit.bottom))
  return (range, visible)
}

@MainActor func snapRest(_ host: SessionView, _ snapshot: Snapshot, _ id: UInt32) -> SnapRest? {
  guard let scroll = host.views[id] as? SnapScroll, !scroll.isTracking else { return nil }
  let box = snapBox(host, id, scroll)
  var range = box.range
  let turn = scroll.isDecelerating ? scroll.snapSettle?.target : nil
  let rows: ExactSceneScrollPlacement? = snapshot.row(id, .scrollplacement)
  let followsRow = turn != nil && snapshot.snapAreas.hasRows(id)
  if followsRow {
    // Placement translates the end of the list into gesture coordinates.
    range.size.height += listSnapTranslation(snapshot, id)
  }
  return SnapRest(
    at: turn ?? scroll.contentOffset, range: range, visible: box.visible,
    placesRows: rows != nil && !followsRow)
}

@MainActor func moveSnap(_ host: SessionView, _ id: UInt32, to offset: CGPoint) {
  guard let scroll = host.views[id] as? SnapScroll else { return }
  // A list places the visible rows, which can move by less than a distant stop.
  // Keep UIKit's deceleration and settle the difference when it finishes.
  if scroll.isDecelerating, scroll.snapSettle != nil, host.snapshot?.snapAreas.hasRows(id) == true {
    scroll.snapSettle?.target = offset
    return
  }
  scroll.snapSettle = nil
  let turned = scroll.isDecelerating
  joinLayout(host) { scroll.setContentOffset(offset, animated: false) }
  // That also ends a turn, and the app has to hear of its end. No report completes while a
  // revision applies.
  guard turned else { return }
  DispatchQueue.main.async { [weak scroll] in
    guard let scroll, !scroll.isDecelerating else { return }
    // An app that reads no scroll position links no report, and its delegate hears of no end.
    scroll.delegate?.scrollViewDidEndDecelerating?(scroll)
  }
}

@MainActor func finishListSnap(_ snapshot: Snapshot, _ scroll: UIScrollView, _ translation: CGFloat)
{
  guard let view = scroll as? SnapScroll, let turn = view.snapSettle,
    snapshot.snapAreas.hasRows(UInt32(clamping: scroll.tag))
  else { return }
  view.snapSettle = nil
  let y = turn.target.y - translation
  if abs(scroll.contentOffset.y - y) > 0.5 { scroll.contentOffset.y = y }
}

extension SessionView {
  @objc func scrollViewWillEndDragging(
    _ scroll: UIScrollView, withVelocity velocity: CGPoint,
    targetContentOffset target: UnsafeMutablePointer<CGPoint>
  ) {
    let view = scroll as? SnapScroll
    defer { projectScrollDrag(self, scroll, velocity, target.pointee) }
    defer { view?.snapDragOrigin = nil }
    let id = UInt32(clamping: scroll.tag)
    guard let s = snapshot, let port: ExactSceneSnapPort = s.row(id, .snapport) else {
      return
    }
    defer {
      finishAuthoredSwipe(self, scroll, &target.pointee.x)
      finishDeleteSwipe(self, scroll, &target.pointee.x)
      if view?.snapDragOrigin != nil {
        view?.snapSettle = (scroll.contentOffset, target.pointee)
      }
    }
    // UIKit projects from the interrupted destination. A second clamp
    // from the fractional drag origin would consume the previous page twice.
    guard !scroll.isPagingEnabled else { return }
    let (range, visible) = snapBox(self, id, scroll)
    var origin = view?.snapDragOrigin
    var flick = CGPoint.zero
    if let view, var from = origin {
      // UIKit measures the velocity in points a millisecond.
      flick = SnapAreas.flick(
        port, speed: CGPoint(x: velocity.x * 1000, y: velocity.y * 1000), from: view.snapDragStart,
        to: scroll.contentOffset, origin: &from)
      origin = from
    }
    target.pointee = s.snapAreas.target(
      id, port, target.pointee, range: range, visible: visible, dragOrigin: origin, flick: flick)
  }
}

private func projectScrollDrag(_: some UIView, _: UIScrollView, _: CGPoint, _: CGPoint) {}
private func finishAuthoredSwipe(_: some UIView, _: UIScrollView, _: inout CGFloat) {}
private func joinLayout(_: some UIView, _ change: () -> Void) { change() }
private func scrollBorder<T>(_: T?) -> CGFloat { 0 }
private func finishDeleteSwipe(_: some UIView, _: UIScrollView, _: inout CGFloat) {}
private func listSnapTranslation<T>(_: T, _: UInt32) -> CGFloat { 0 }
