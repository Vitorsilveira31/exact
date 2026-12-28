import UIKit

/// The tab controller fills the outlet. Only its bar takes space from the box around the list.
final class PageTabController: UITabBarController {
  var listBox: CGRect? {
    didSet { if listBox != oldValue { viewIfLoaded?.setNeedsLayout() } }
  }
  private var fitted: CGRect?
  private weak var column: UIView?
  private var lift: CGFloat = 0

  func placeList(_ box: CGRect, keyboard: CGFloat) {
    // The session can resize before the scene moves the box. Once it follows the keyboard,
    // keep that offset through changes to the space below the list.
    if let bottom = listBox?.maxY, keyboard > 0 {
      let shift = bottom - box.maxY
      if abs(shift - keyboard) < 1 || (lift > 0 && abs(shift - lift) >= 1) {
        lift = keyboard
      }
    } else {
      // A list first shown over an open keyboard starts in the shortened viewport.
      lift = keyboard
    }
    var room = box
    room.size.height += lift
    listBox = room
  }

  override func viewDidLayoutSubviews() {
    super.viewDidLayoutSubviews()
    guard listBox != nil || fitted != nil || column != nil else { return }
    fitColumn(afterLayout: false)
    guard let parent = tabBar.superview else { return }
    let whole = parent.convert(view.bounds, from: view)
    let bar = tabBar.frame
    // UIKit can keep the last frame or lay the bar out from scratch.
    let ours = bar == fitted
    fitted = nil
    guard ours || (bar.width == whole.width && bar.height < bar.width && bar.midY > whole.midY)
    else { return }
    let room = parent.convert(listBox ?? view.bounds, from: view)
    let left = max(whole.minX, room.minX)
    let right = min(whole.maxX, room.maxX)
    var frame = CGRect(x: whole.minX, y: bar.minY, width: whole.width, height: bar.height)
    if right > left, right - left < whole.width {
      frame.origin.x = left
      frame.size.width = right - left
      fitted = frame
    }
    if frame != bar { tabBar.frame = frame }
  }

  private func fitColumn(afterLayout: Bool) {
    let bottom = listBox?.maxY ?? view.bounds.maxY
    guard tabBar.bounds.height > tabBar.bounds.width, bottom > 0, bottom < view.bounds.maxY,
      #available(iOS 27.0, *)
    else {
      if let column, let parent = column.superview { column.frame = parent.bounds }
      column = nil
      return
    }
    if column?.isDescendant(of: view) != true {
      column = columnHost()
      // The first layout can precede the tab buttons. Check once after UIKit places them.
      if column == nil, !afterLayout {
        DispatchQueue.main.async { [weak self] in self?.fitColumn(afterLayout: true) }
      }
    }
    if let column, column.frame.height != bottom { column.frame.size.height = bottom }
  }

  /// UIKit draws the vertical capsule beside UITabBar. Follow a tab up to its full-size
  /// host. Leave the layout alone if that would resize the bar itself or the page.
  @available(iOS 27.0, *)
  func columnHost() -> UIView? {
    guard let page = selectedViewController?.viewIfLoaded else { return nil }
    // Tabs under More have no frame in the capsule.
    for tab in tabs.reversed() {
      guard let rect = tab.frame(in: view), !rect.isEmpty,
        let hit = view.hitTest(CGPoint(x: rect.midX, y: rect.midY), with: nil)
      else { continue }
      if let host = columnHost(from: hit, beside: page) { return host }
    }
    return nil
  }

  private func columnHost(from button: UIView, beside page: UIView) -> UIView? {
    var hit = button
    while let parent = hit.superview, !tabBar.isDescendant(of: parent),
      !page.isDescendant(of: parent)
    {
      if let outer = parent.superview, tabBar.isDescendant(of: outer),
        !page.isDescendant(of: outer), hit.frame == parent.bounds,
        parent.bounds.size == view.bounds.size
      {
        return hit
      }
      hit = parent
    }
    return nil
  }
}

/// A tab controller placed beside the route or the list must still cover the outlet.
@MainActor func canPlaceTabs(in parent: UIView, over target: UIView) -> Bool {
  var at = parent
  while at !== target {
    guard !(at is UIScrollView), !cuts(at, target), let next = at.superview else { return false }
    at = next
  }
  return true
}

/// Whether `view` clips a part of what fills `target`.
@MainActor private func cuts(_ view: UIView, _ target: UIView) -> Bool {
  let whole = view.convert(target.bounds, from: target)
  if view.clipsToBounds, !view.bounds.contains(whole) { return true }
  guard let mask = view.layer.mask else { return false }
  let shape = (mask as? CAShapeLayer)?.path?.boundingBoxOfPath ?? mask.bounds
  return !shape.contains(mask.convert(whole, from: view.layer))
}

extension SessionView {
  // UIKit tests earlier elements first, and the page comes before the bar that covers its rows.
  @available(iOS 18.0, *)
  override func accessibilityHitTest(_ point: CGPoint, event: UIEvent?) -> Any? {
    let found = super.accessibilityHitTest(point, event: event)
    guard found != nil, let touched = hitTest(point, with: event),
      let bar = tabBarAccessibleViews().first(where: { touched.isDescendant(of: $0) })
    else { return found }
    return bar.accessibilityHitTest(convert(point, to: bar), event: event) ?? found
  }
}

extension TabBarHost {
  func fitPage(_ page: UIView, in container: UIView) {
    var frame = container.bounds
    frame.size.height = max(0, frame.height - underKeyboard)
    guard page.frame != frame else { return }
    // Core Animation can start an animation outside the window twice and end it once. A UI test
    // then waits for it before every step.
    if page.window != nil {
      page.frame = frame
      return
    }
    UIView.performWithoutAnimation { page.frame = frame }
  }
}
