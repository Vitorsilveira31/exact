import UIKit

class SwipeScroll: SwipeScrollBase {
  fileprivate var row: SwipeRow?
  fileprivate var placing = false
  fileprivate var swipeDrag: (row: SwipeRow, start: CGFloat, origin: CGFloat)?
  fileprivate weak var tap: SwipeTap?
  fileprivate var targets: [NSObject] = [] {
    willSet { for target in targets { setElementActions(.swipe, [], on: target) } }
  }
  fileprivate var seen: (revision: UInt64, tag: Int)?

  override func layoutSubviews() {
    super.layoutSubviews()
    updateRow()
  }

  override func didMoveToSuperview() {
    super.didMoveToSuperview()
    if superview == nil { resetSwipe() }
  }

  fileprivate func resetSwipe() {
    seen = nil
    replace(with: nil)
  }

  fileprivate func updateRow() {
    guard let scene = (delegate as? SessionView)?.snapshot else { return }
    guard seen?.revision != scene.header.revision || seen?.tag != tag else { return }
    seen = (scene.header.revision, tag)
    replace(with: SwipeRow(scene, UInt32(clamping: tag)))
    if let row, !targets.isEmpty { applyActions(scene, row) }
  }

  fileprivate func replace(with next: SwipeRow?) {
    guard row != next else { return }
    placing = true
    defer { placing = false }
    let previous = row
    row = next
    let delta = (previous?.left ?? 0) - (next?.left ?? 0)
    if delta != 0 { contentInset.left += delta }
    if previous?.content != next?.content || previous?.generation != next?.generation
      || previous?.id != next?.id || previous?.closed != next?.closed
    {
      if tap?.opened === self { tap?.detach() }
      targets = []
      swipeDrag = nil
      contentOffset.x = next?.closed ?? 0
      if let next, previous?.id == next.id, previous?.generation == next.generation {
        reportSwipePlacement(self, next.id, next.generation, next.closed)
      }
    }
  }

  fileprivate func applyActions(_ scene: Snapshot, _ row: SwipeRow) {
    let actions = (row.leading + row.trailing).compactMap {
      button -> ElementAction? in
      guard button.enabled else { return nil }
      return ElementAction(name: scene.name(button.id)) { [weak self] _ in
        guard let self, self.row != nil, let host = self.delegate as? SessionView,
          host.views[row.id] === self, let current = host.snapshot,
          row.accepts(button, in: current),
          let control = host.views[button.id] as? UIControl
        else { return false }
        self.close()
        host.press(control)
        return true
      }
    }
    for target in targets { setElementActions(.swipe, actions, on: target) }
  }

  fileprivate func close() {
    if tap?.opened === self { tap?.detach() }
    guard let row else { return }
    setContentOffset(CGPoint(x: row.closed, y: contentOffset.y), animated: true)
  }

  override func gestureRecognizerShouldBegin(_ gesture: UIGestureRecognizer) -> Bool {
    guard super.gestureRecognizerShouldBegin(gesture) else { return false }
    if gesture === panGestureRecognizer {
      updateRow()
      guard let row else { return true }
      // UIScrollView can reset the translation mid-drag. Keep the pan origin in the window.
      let pan = panGestureRecognizer
      let origin = pan.location(in: nil).x - pan.translation(in: nil).x
      swipeDrag = (row, contentOffset.x, origin)
    }
    return true
  }
}

@MainActor func resetAuthoredSwipe(_ host: SessionView, _ scroll: UIScrollView) {
  (scroll as? SwipeScroll)?.resetSwipe()
}

@MainActor func finishAuthoredSwipe(
  _ host: SessionView, _ view: UIScrollView, _ target: inout CGFloat
) {
  guard let scroll = view as? SwipeScroll else { return }
  guard let (row, start, origin) = scroll.swipeDrag else { return }
  scroll.swipeDrag = nil
  target = row.closed
  let pan = scroll.panGestureRecognizer
  guard pan.state == .ended, scroll.window != nil, host.views[row.id] === scroll,
    let scene = host.snapshot, SwipeRow(scene, row.id) == row, !scene.inert(row.id)
  else { return }
  let result = row.release(
    from: start, travel: origin - pan.location(in: nil).x, width: scroll.bounds.width)
  target = result.x
  presentSwipe(host, scroll, row, target, result.press)
}

@MainActor func swipeOffsetWritten(_ host: SessionView, _ page: UIScrollView, _ target: CGPoint) {
  if let scroll = page as? SwipeScroll {
    scroll.updateRow()
    if let row = scroll.row {
      if abs(target.x - row.closed) < 1 {
        scroll.tap?.detach()
      } else {
        presentSwipe(host, scroll, row, target.x, nil)
      }
      return
    }
  }
  for root in sequence(first: page as UIView, next: \.superview) {
    for case let tap as SwipeTap in root.gestureRecognizers ?? []
    where tap.opened?.isDescendant(of: page) == true {
      tap.dismiss()
    }
  }
}

@MainActor private func presentSwipe(
  _ host: SessionView, _ scroll: SwipeScroll, _ row: SwipeRow, _ target: CGFloat, _ press: UInt32?
) {
  guard
    let root = sequence(first: scroll as UIView, next: \.superview).first(where: {
      $0 === host || $0.next is UIViewController
    })
  else { return }
  let tap = root.gestureRecognizers?.first { $0 is SwipeTap } as? SwipeTap
  if tap?.opened === scroll { tap?.detach() } else { tap?.opened?.close() }
  if let id = press, let control = host.views[id] as? UIControl {
    host.press(control)
  } else if abs(target - row.closed) >= 1 {
    let dismiss = SwipeTap(target: nil, action: nil)
    dismiss.cancelsTouchesInView = false
    dismiss.addTarget(dismiss, action: #selector(dismiss.dismiss))
    root.addGestureRecognizer(dismiss)
    dismiss.watch(scroll)
    scroll.tap = dismiss
  }
}

private final class SwipeTap: UITapGestureRecognizer {
  weak var opened: SwipeScroll?
  private var observations: [NSKeyValueObservation] = []

  func watch(_ row: SwipeScroll) {
    opened = row
    for case let page as UIScrollView in sequence(first: row as UIView, next: \.superview)
      .dropFirst()
    {
      observations.append(
        page.observe(\.contentOffset, options: [.old, .new]) { [weak self] page, change in
          guard change.oldValue != change.newValue else { return }
          MainActor.assumeIsolated {
            guard page.isDragging || page.isDecelerating else { return }
            self?.dismiss()
          }
        })
    }
  }

  @objc func dismiss() {
    opened?.close()
  }

  func detach() {
    observations.removeAll()
    opened = nil
    view?.removeGestureRecognizer(self)
  }
}

@MainActor func swipeAccessibility(
  _ host: SessionView, _ id: UInt32, _ read: ([UInt32]) -> [Any]
) -> [Any]? {
  guard let scroll = host.views[id] as? SwipeScroll, let scene = host.snapshot else { return nil }
  scroll.targets = []
  scroll.updateRow()
  guard let row = scroll.row else { return nil }
  let elements = read([row.content])
  scroll.targets = elements.compactMap { $0 as? NSObject }
  scroll.applyActions(scene, row)
  return elements
}

private func reportSwipePlacement(_: some UIView, _: UInt32, _: UInt32, _: CGFloat) {}

@MainActor func placingSwipe(_ scroll: UIScrollView) -> Bool {
  (scroll as? SwipeScroll)?.placing == true
}
