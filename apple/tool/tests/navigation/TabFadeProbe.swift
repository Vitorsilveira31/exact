import UIKit

// A process launched outside an app has no rendered window for UIKit to copy.
private final class BarWindow: UIWindow {
  override func resizableSnapshotView(
    from rect: CGRect, afterScreenUpdates: Bool, withCapInsets: UIEdgeInsets
  ) -> UIView? {
    guard !rect.isEmpty, rect.height < bounds.height, !afterScreenUpdates else { return nil }
    return UIView(frame: rect)
  }
}

@main
@MainActor
final class TabFadeProbe: NSObject, UINavigationControllerDelegate {
  let session = SessionView()
  var hiding = true
  var checked = 0

  func navigationController(
    _ nav: UINavigationController, willShow page: UIViewController, animated: Bool
  ) {
    guard #available(iOS 18, *), animated, let tabs = nav.tabBarController else { return }
    let before = tabs.view.subviews
    prepareTabFade(session, nav, page)
    if hiding {
      let copy = tabs.view.subviews.first { !before.contains($0) }
      check(tabs.isTabBarHidden && copy?.isUserInteractionEnabled == false, "missing bar snapshot")
    } else {
      check(!tabs.isTabBarHidden && tabs.tabBar.superview?.alpha == 0, "bar appeared at once")
    }
    checked += 1
  }

  func check(_ ok: Bool, _ message: String) {
    if !ok {
      fputs("FAIL: \(message)\n", stderr)
      exit(2)
    }
  }

  static func main() {
    guard #available(iOS 18, *) else {
      print("TAB_FADE_SKIPPED")
      return
    }
    let probe = TabFadeProbe()
    let session = probe.session
    let window = BarWindow(frame: UIScreen.main.bounds)
    let owner = UIViewController()
    window.rootViewController = owner
    window.isHidden = false
    session.frame = window.bounds
    owner.view.addSubview(session)
    session.owner = owner
    let root = UIViewController()
    let nav = UINavigationController(rootViewController: root)
    owner.addChild(nav)
    session.addSubview(nav.view)
    nav.view.frame = session.bounds
    nav.didMove(toParent: owner)
    session.navigation[10] = nav

    let snap = Snapshot()
    snap.all = [1, 10, 2, 3, 4]
    snap.parents = [1: -1, 10: 1, 2: 1, 3: 2, 4: 2]
    snap.kids = [1: [10, 2], 2: [3, 4]]
    snap.sideTexts.texts[3] = "4:Home10:house.fill0:"
    snap.sideTexts.texts[4] = "8:Settings4:gear0:"
    session.snapshot = snap
    snap.tabBarRow = ExactSceneTabBar(
      node: 2, outlet: 10, selected_index: 0, hidden: 0, accessory: 0)
    snap.itemRows[3] = ExactSceneTabBarItem(node: 3, bar: 2, ordinal: 0, flags: 1)
    snap.itemRows[4] = ExactSceneTabBarItem(node: 4, bar: 2, ordinal: 1, flags: 0)
    session.syncTabBarHost()
    window.layoutIfNeeded()
    nav.delegate = probe
    func settle() {
      let deadline = Date().addingTimeInterval(10)
      while nav.transitionCoordinator != nil && deadline.timeIntervalSinceNow > 0 {
        RunLoop.main.run(mode: .default, before: deadline)
      }
      probe.check(nav.transitionCoordinator == nil, "transition did not settle")
    }
    snap.tabBarRow?.hidden = 1
    nav.pushViewController(UIViewController(), animated: true)
    nav.view.layoutIfNeeded()
    session.syncTabBarHost()
    settle()
    probe.hiding = false
    nav.popViewController(animated: true)
    nav.view.layoutIfNeeded()
    settle()
    probe.check(probe.checked == 2, "missing animated push or pop")
    probe.check(nav.tabBarController?.tabBar.superview?.alpha == 1, "bar did not return")
    let tabs = nav.tabBarController as! PageTabController
    // A guard kept the detail state after Back previewed the root.
    session.syncTabBarHost()
    probe.check(tabs.isTabBarHidden, "Back ignored the guard")
    session.pendingPops[10] = root
    snap.tabBarRow?.hidden = 0
    session.syncTabBarHost()
    probe.check(tabs.isTabBarHidden, "staged pop revealed the bar early")
    session.pendingPops[10] = nil
    session.syncTabBarHost()
    probe.check(!tabs.isTabBarHidden, "skipped pop left the bar hidden")
    let (copy, complete) = tabs.beginTabFade(hidden: true, animated: true, reduceMotion: true)
    probe.check(copy == nil && tabs.isTabBarHidden, "Reduce Motion copied the bar")
    complete(false)
    let (preview, finish) = tabs.beginTabFade(hidden: false, animated: true, reduceMotion: false)
    probe.check(preview?.alpha == 0 && !tabs.isTabBarHidden, "missing swipe preview")
    finish(true)
    probe.check(tabs.isTabBarHidden && preview?.alpha == 1, "cancelled swipe kept the preview")
    let (live, done) = tabs.beginTabFade(hidden: false, animated: true, reduceMotion: true)
    probe.check(live == nil && !tabs.isTabBarHidden, "Reduce Motion faded the bar")
    done(false)

    let column = UIView(frame: CGRect(x: 0, y: 0, width: 60, height: 600))
    let bar = CGRect(x: 5, y: 200, width: 50, height: 180)
    let reveal = tabs.columnReveal(column, rect: bar)
    let outside = column.mask?.layer.sublayers?.first as? CAShapeLayer
    probe.check(
      outside?.fillRule == .evenOdd
        && outside?.path?.contains(CGPoint(x: 30, y: 20), using: .evenOdd) == true
        && outside?.path?.contains(CGPoint(x: 30, y: 250), using: .evenOdd) == false
        && reveal.view.superview === column.mask && reveal.view.frame == bar
        && reveal.view.alpha == 0,
      "column mask did not isolate the tabs")
    reveal.restore()
    probe.check(column.mask == nil, "column mask remained")
    window.isHidden = true
    print("TAB_FADE_PASSED")
  }
}
