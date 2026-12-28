import UIKit

// A swipe starts before the scene changes. Keep the last projected visibility on each
// page so UIKit can preview it without committing Back.
private final class TabVisibility {
  static let key = TabVisibility()
  static func address() -> UnsafeRawPointer {
    UnsafeRawPointer(Unmanaged.passUnretained(key).toOpaque())
  }
}

@MainActor func rememberTabVisibility(_ session: SessionView, _ bar: ExactSceneTabBar) -> Bool {
  guard #available(iOS 18, *), let nav = session.navigation[bar.outlet] else { return false }
  let pending = session.pendingPops[bar.outlet]
  let change = nav.transitionCoordinator
  let page =
    pending
    ?? (change?.initiallyInteractive == true
      ? change?.viewController(forKey: .from) : nav.topViewController)
  guard let page else { return false }
  let hidden = bar.hidden != 0
  if (objc_getAssociatedObject(page, TabVisibility.address()) as? Bool) != hidden {
    objc_setAssociatedObject(
      page, TabVisibility.address(), hidden, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
  // A staged pop starts after the applier finishes.
  return pending != nil
}

@MainActor func prepareTabFade(
  _ session: SessionView, _ nav: UINavigationController, _ page: UIViewController
) {
  guard #available(iOS 18, *), let host = TabBarHost.attached(to: session),
    let tabs = host.tabController, nav.tabBarController === tabs,
    let bar: ExactSceneTabBar = session.snapshot?.row(host.barNode, .tabbar),
    session.navigation[bar.outlet] === nav
  else { return }
  let change = nav.transitionCoordinator
  guard change?.isCancelled != true else { return }
  var hidden = bar.hidden != 0
  // A link can open a stack before its root has appeared. The scene only gives us
  // the current bar, so keep it until Back commits if the root has no history.
  if let from = change?.viewController(forKey: .from), !nav.viewControllers.contains(from),
    let previous = objc_getAssociatedObject(page, TabVisibility.address()) as? Bool
  {
    hidden = previous
  }
  guard tabs.isTabBarHidden != hidden else { return }
  UIView.performWithoutAnimation {
    let (target, finish) = tabs.beginTabFade(
      hidden: hidden, animated: change?.isAnimated == true,
      reduceMotion: UIAccessibility.isReduceMotionEnabled)
    guard let change else { return }
    let enabled = UIView.areAnimationsEnabled
    UIView.setAnimationsEnabled(true)
    defer { UIView.setAnimationsEnabled(enabled) }
    if !change.animate(
      alongsideTransition: { _ in target?.alpha = hidden ? 0 : 1 },
      completion: { finish($0.isCancelled) })
    {
      finish(false)
    }
  }
}

extension PageTabController {
  @available(iOS 18, *)
  func beginTabFade(hidden: Bool, animated: Bool, reduceMotion: Bool) -> (UIView?, (Bool) -> Void) {
    let fade = animated && !reduceMotion
    let ghost = fade && hidden ? barSnapshot() : nil
    setTabBarHidden(hidden, animated: false)
    let reveal = fade && !hidden ? barReveal() : nil
    return (
      ghost ?? reveal?.view,
      { cancelled in
        ghost?.removeFromSuperview()
        reveal?.restore()
        if cancelled { self.setTabBarHidden(!hidden, animated: false) }
      }
    )
  }

  private var outline: CGRect {
    if #available(iOS 27, *) {
      let items = tabs.compactMap { $0.frame(in: view) }.filter { !$0.isEmpty }
      if !items.isEmpty {
        let buttons = items.reduce(CGRect.null) { $0.union($1) }
        // The glass extends beyond the buttons on all four sides.
        let inset: CGFloat = buttons.height > buttons.width ? 2 : 4
        return buttons.insetBy(dx: -inset, dy: -inset)
      }
    }
    guard tabBar.superview != nil else { return .zero }
    // Before UIKit exposed tab frames, the glass group itself supplied the outline.
    if #available(iOS 26, *),
      let group = tabBar.subviews.first(where: {
        !$0.isHidden && $0.bounds.width > $0.bounds.height && $0.bounds.width < tabBar.bounds.width
      })
    {
      return group.convert(group.bounds, to: view)
    }
    return tabBar.convert(tabBar.bounds, to: view)
  }

  fileprivate func barSnapshot() -> UIView? {
    let box = outline
    guard let window = view.window, !box.isEmpty,
      let copy = window.resizableSnapshotView(
        from: view.convert(box, to: window), afterScreenUpdates: false, withCapInsets: .zero)
    else { return nil }
    copy.frame = box
    copy.isUserInteractionEnabled = false
    copy.accessibilityElementsHidden = true
    if #available(iOS 26, *) {
      copy.layer.cornerRadius = min(box.width, box.height) / 2
      copy.clipsToBounds = true
    }
    view.addSubview(copy)
    return copy
  }

  fileprivate func barReveal() -> (view: UIView, restore: () -> Void)? {
    guard let page = selectedViewController?.viewIfLoaded else { return nil }
    view.layoutIfNeeded()
    let box = outline
    guard !box.isEmpty else { return nil }
    if box.width >= box.height {
      // A floating bar on a wide screen can live outside UITabBar.
      let center = CGPoint(x: box.midX, y: box.midY)
      guard
        let holder = tabBar.superview
          ?? view.subviews.last(where: {
            !page.isDescendant(of: $0) && $0.frame.contains(center)
          }), !page.isDescendant(of: holder)
      else { return nil }
      let alpha = holder.alpha
      holder.alpha = 0
      return (holder, { holder.alpha = alpha })
    }
    // The column also draws page buttons. Keep the rest of its mask opaque.
    guard #available(iOS 27, *), let holder = columnHost(), holder.layer.mask == nil else {
      return nil
    }
    return columnReveal(holder, rect: holder.convert(box, from: view))
  }

  func columnReveal(_ holder: UIView, rect: CGRect) -> (view: UIView, restore: () -> Void) {
    let mask = UIView(frame: holder.bounds)
    let path = UIBezierPath(rect: mask.bounds)
    path.append(UIBezierPath(rect: rect))
    let outside = CAShapeLayer()
    outside.fillRule = .evenOdd
    outside.path = path.cgPath
    mask.layer.addSublayer(outside)
    let inside = UIView(frame: rect)
    inside.backgroundColor = .black
    inside.alpha = 0
    mask.addSubview(inside)
    holder.mask = mask
    return (inside, { if holder.mask === mask { holder.mask = nil } })
  }
}
