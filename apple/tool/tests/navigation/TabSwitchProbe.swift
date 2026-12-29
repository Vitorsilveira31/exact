import ObjectiveC
import UIKit

// Capture the tab presentation on iPad and the accessory trait for Play on iPhone.
struct ExactContentOwnerId {
  var node: UInt32 = 21
  var generation: UInt32 = 1
}

struct ExactSafeAreaInsets {
  var top, right, bottom, left: Float
}

struct ExactLayoutRegions {}

enum FoldHost {
  static func sampleRegions(of: UIView, families: UInt8) -> ExactLayoutRegions {
    fatalError("unexpected region request")
  }
}

extension Snapshot {
  var header: Snapshot { self }
  var revision: UInt64 { 1 }
}

extension SessionView {
  var session: SessionView? { self }

  func samplePlacement() -> UInt16? {
    reportedPlacement = nil
    _ = sampleViewGeometry(self)
    return reportedPlacement
  }
}

@MainActor func exact_session_next_view_geometry(
  _: SessionView, _ cursor: inout Int, _: inout ExactContentOwnerId
) -> UInt16 {
  defer { cursor += 1 }
  return cursor == 0 ? (UIDevice.current.userInterfaceIdiom == .pad ? 1024 : 512) : 0
}

@MainActor func exact_session_update_view_geometry(
  _ session: SessionView, _: UInt64, _: ExactContentOwnerId, _: UnsafePointer<ExactLayoutRegions>?,
  _: UnsafePointer<ExactSafeAreaInsets>?, _: UnsafePointer<ExactSafeAreaInsets>?,
  _ placement: UInt16
) -> Int {
  session.reportedPlacement = placement
  return 1
}

// Records what `TabBarHost` asks of UIKit in a window on each sync: every tab bar hide or show, and
// for every tab selection whether the selected slot already holds the outlet's navigation
// controller and whether animations were on.
@MainActor
final class RecordingWindow: UIWindow {
  var frameUpdates: [Bool] = []
  var nav: UINavigationController?
  var barCalls: [Bool] = []
  var selections: [(holdsNav: Bool, animated: Bool)] = []
  var failures: [String] = []

  func reset() {
    barCalls = []
    selections = []
  }

  func check(_ ok: Bool, _ message: String) {
    if !ok { failures.append(message) }
  }
}

@MainActor func nativeViewsShown(_ host: SessionView) {
  guard let window = host.window as? RecordingWindow, let tabs = window.nav?.tabBarController else {
    return
  }
  window.frameUpdates.append(tabs.view.isHidden)
}

@available(iOS 18.0, *)
extension UITabBarController {
  @objc func recordSetTabBarHidden(_ hidden: Bool, animated: Bool) {
    MainActor.assumeIsolated {
      (viewIfLoaded?.window as? RecordingWindow)?.barCalls.append(hidden)
    }
    recordSetTabBarHidden(hidden, animated: animated)
  }

  @objc func recordSetSelectedTab(_ tab: UITab?) {
    MainActor.assumeIsolated {
      guard let window = viewIfLoaded?.window as? RecordingWindow else { return }
      let holds = tab?.viewController?.children.contains { $0 === window.nav } ?? false
      window.selections.append((holdsNav: holds, animated: UIView.areAnimationsEnabled))
    }
    recordSetSelectedTab(tab)
  }

  static func record() {
    for (original, recorder) in [
      (
        #selector(UITabBarController.setTabBarHidden(_:animated:)),
        #selector(UITabBarController.recordSetTabBarHidden(_:animated:))
      ),
      (
        #selector(setter: UITabBarController.selectedTab),
        #selector(UITabBarController.recordSetSelectedTab(_:))
      ),
    ] {
      method_exchangeImplementations(
        class_getInstanceMethod(UITabBarController.self, original)!,
        class_getInstanceMethod(UITabBarController.self, recorder)!)
    }
  }
}

@MainActor
private final class LayoutProbe: UIView {
  var passes = 0

  override func layoutSubviews() {
    super.layoutSubviews()
    passes += 1
  }
}

private final class PlayButton: UIButton {
  override var canBecomeFirstResponder: Bool { true }
}

@main
@MainActor
struct TabSwitchMain {
  @available(iOS 18, *)
  static func checkSidebars() {
    func make() -> (UIWindow, UITabBarController, SessionView) {
      let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 1100, height: 820))
      let tabs = UITabBarController()
      tabs.mode = .tabSidebar
      let page = UIViewController()
      let root = UITab(title: "Library", image: nil, identifier: "library") { _ in page }
      let group = UITabGroup(
        title: "Decks", image: nil, identifier: "decks", children: [],
        viewControllerProvider: { _ in UIViewController() })
      group.sidebarAppearance = .rootSection
      group.preferredPlacement = .sidebarOnly
      tabs.tabs = [root, group]
      window.rootViewController = tabs
      window.isHidden = false
      window.layoutIfNeeded()
      let host = SessionView(frame: window.bounds)
      host.snapshot = Snapshot()
      host.views[21] = page.view
      return (window, tabs, host)
    }
    let (first, a, host) = make()
    let (second, b, other) = make()
    UIView.setAnimationsEnabled(false)
    a.sidebar.isHidden = false
    b.sidebar.isHidden = true
    first.layoutIfNeeded()
    second.layoutIfNeeded()
    precondition(first.bounds == second.bounds)
    precondition(host.samplePlacement() == 0xd0, "missing sidebar groups")
    precondition(other.samplePlacement() == 0x10, "hidden sidebar still shows groups")

    // Hiding the bar leaves an open sidebar in the content layout.
    a.setTabBarHidden(true, animated: false)
    first.layoutIfNeeded()
    precondition(a.isTabBarHidden && !a.sidebar.isHidden)
    precondition(host.samplePlacement() == 0xd0, "hiding the bar lost the visible sidebar")
    a.setTabBarHidden(false, animated: false)
    first.layoutIfNeeded()
    let requests = host.viewportRequests
    a.sidebar.isHidden = true
    first.layoutIfNeeded()
    precondition(host.viewportRequests > requests)
    precondition(host.samplePlacement() == 0x10)

    a.sidebar.isHidden = false
    first.layoutIfNeeded()
    precondition(host.samplePlacement() == 0xd0)
    first.frame.size.width = 390
    first.layoutIfNeeded()
    precondition(a.traitCollection.horizontalSizeClass == .compact && a.sidebar.isHidden)
    precondition(a.tabBar.window === first && !a.tabBar.isHidden)
    precondition(host.samplePlacement() == 0x20, "compact bar should be at the bottom")
    first.rootViewController = nil
    precondition(host.samplePlacement() == 0)
    precondition(other.samplePlacement() == 0x10)
  }

  static func main() {
    guard #available(iOS 18.0, *) else {
      print("TAB_SWITCH_SKIPPED: UITab needs iOS 18")
      exit(0)
    }
    if UIDevice.current.userInterfaceIdiom == .pad {
      checkSidebars()
      print("SIDEBARS_PASSED")
      exit(0)
    }
    UITabBarController.record()
    let window = RecordingWindow(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    let owner = UIViewController()
    window.rootViewController = owner
    window.isHidden = false
    let session = SessionView(frame: window.bounds)
    owner.view.addSubview(session)
    session.owner = owner

    // The outlet's navigation controller starts in the session, as the navigation host mounts it.
    let nav = UINavigationController(rootViewController: UIViewController())
    owner.addChild(nav)
    session.addSubview(nav.view)
    nav.view.frame = session.bounds
    nav.didMove(toParent: owner)
    session.navigation[10] = nav
    window.nav = nav

    // Root (1) -> [outlet (10), tablist (2) -> tabs (3, 4)]
    let snap = Snapshot()
    snap.all = [1, 10, 2, 3, 4]
    snap.parents = [1: -1, 10: 1, 2: 1, 3: 2, 4: 2]
    snap.kids = [1: [10, 2], 2: [3, 4]]
    snap.sideTexts.texts[3] = "4:Home10:house.fill0:"
    snap.sideTexts.texts[4] = "8:Settings4:gear0:"
    session.snapshot = snap

    func sync(selected: UInt32, hidden: Bool, accessory: UInt32 = 0) {
      snap.tabBarRow = ExactSceneTabBar(
        node: 2, outlet: 10, selected_index: selected, hidden: hidden ? 1 : 0, accessory: accessory)
      snap.itemRows[3] = ExactSceneTabBarItem(
        node: 3, bar: 2, ordinal: 0, flags: selected == 0 ? 1 : 0)
      snap.itemRows[4] = ExactSceneTabBarItem(
        node: 4, bar: 2, ordinal: 1, flags: selected == 1 ? 1 : 0)
      window.reset()
      session.syncTabBarHost()
    }
    func tabs() -> UITabBarController? {
      owner.children.compactMap { $0 as? UITabBarController }.first
    }
    func checkSelections(_ step: String, animated: Bool = false) {
      for selection in window.selections {
        window.check(
          selection.holdsNav,
          "\(step): UIKit selected a tab before its slot held the navigation controller")
        window.check(
          selection.animated == animated, "\(step): unexpected tab selection animation")
      }
    }
    func checkShown(_ step: String) {
      guard let tbc = tabs(), let slot = tbc.selectedTab?.viewController else {
        window.check(false, "\(step): no tab controller with a selected slot")
        return
      }
      tbc.view.layoutIfNeeded()
      window.check(nav.parent === slot, "\(step): the selected slot does not hold the stack")
      window.check(nav.view.window === window, "\(step): the stack is not in the window")
      window.check(
        nav.view.frame == slot.view.bounds,
        "\(step): the stack frame \(nav.view.frame) is not the slot's \(slot.view.bounds)")
    }

    // 1. Entering a route that hides the bar never shows it.
    sync(selected: 0, hidden: true)
    window.check(
      window.barCalls == [true], "entry: a hidden tab bar was shown: calls \(window.barCalls)")
    checkSelections("entry")
    checkShown("entry")

    // 2. A sync that changes nothing leaves UIKit alone and keeps the controller.
    sync(selected: 0, hidden: false)
    let tbc = tabs()
    sync(selected: 0, hidden: false)
    window.check(
      window.barCalls.isEmpty && window.selections.isEmpty && tabs() === tbc,
      "unchanged: hidden \(window.barCalls), selections \(window.selections.count)")

    // Keep pending work in both controllers until UIKit lays out the hierarchy.
    if let tbc {
      tbc.view.layoutIfNeeded()
      nav.view.frame.size.height -= 1
      let probes = [tbc.view!, nav.view!].map { parent in
        let probe = LayoutProbe(frame: CGRect(x: 0, y: 0, width: 10, height: 10))
        parent.addSubview(probe)
        probe.setNeedsLayout()
        return probe
      }
      session.layoutTabBarHost()
      window.check(probes.allSatisfy { $0.passes == 0 }, "resize: forced child layout")
      tbc.view.layoutIfNeeded()
      window.check(probes.allSatisfy { $0.passes > 0 }, "resize: missing child layout")
      probes.forEach { $0.removeFromSuperview() }
      checkShown("resize")

      // Seed the frame UIKit can leave when the bar changes edges.
      let bar = tbc.tabBar
      if let parent = bar.superview {
        let original = bar.frame
        let covering = parent.convert(tbc.view.bounds, from: tbc.view)
        bar.frame = covering
        window.check(!tbc.view.layer.needsLayout(), "resize: pending layout before recovery")
        session.layoutTabBarHost()
        window.check(tbc.view.layer.needsLayout(), "resize: stranded full-size bar")
        window.check(bar.frame == covering, "resize: overrode the native bar frame")
        window.check(window.barCalls.isEmpty, "resize: changed bar visibility")
        bar.frame = original
        tbc.view.layoutIfNeeded()
        session.layoutTabBarHost()
        window.check(!tbc.view.layer.needsLayout(), "resize: invalidated a settled bar")
      } else {
        window.check(false, "resize: unmounted bar")
      }
    }

    // 3. The renderer disables animations while applying the revision.
    UIView.performWithoutAnimation {
      sync(selected: 1, hidden: false)
      window.check(!UIView.areAnimationsEnabled, "switch: enabled animations for the renderer")
    }
    window.check(window.selections.count == 1, "switch: \(window.selections.count) selections")
    window.check(window.barCalls.isEmpty, "switch: the bar was hidden or shown: \(window.barCalls)")
    if #available(iOS 26.0, *) {
      checkSelections("switch", animated: !UIAccessibility.isReduceMotionEnabled)
    } else {
      checkSelections("switch")
    }
    checkShown("switch")

    // 4. Switching to a tab whose route hides the bar hides it once.
    sync(selected: 0, hidden: true)
    window.check(window.selections.count == 1, "hidden switch: \(window.selections.count)")
    window.check(window.barCalls == [true], "hidden switch: calls \(window.barCalls)")
    checkSelections("hidden switch")
    checkShown("hidden switch")

    // 5. When the tablist leaves and returns, the stack enters a shown bar from outside the tabs,
    //    which hides and shows the bar once: an unfolded iPhone Duo needs it to show the floating bar.
    snap.tabBarRow = nil
    session.syncTabBarHost()
    window.check(nav.parent === owner, "no tablist: the stack did not return to the session")
    sync(selected: 1, hidden: false)
    window.check(
      window.barCalls == [true, false],
      "re-entry: a stack entering a shown bar did not hide and show it: calls \(window.barCalls)")
    checkSelections("re-entry")
    checkShown("re-entry")

    session.navigation[10] = nil
    sync(selected: 1, hidden: true)
    window.check(tabs()?.view.isHidden == true, "empty tabs stayed visible")
    session.navigation[10] = nav
    sync(selected: 1, hidden: true)
    window.check(window.frameUpdates == [true, false], "drawing missed the tab controller change")

    if #available(iOS 26, *), let tabs = tabs() {
      let strip = UIStackView(frame: CGRect(x: 0, y: 0, width: 300, height: 44))
      let play = PlayButton()
      play.setTitle("Play", for: .normal)
      strip.addArrangedSubview(UILabel())
      strip.addArrangedSubview(UIProgressView())
      strip.addArrangedSubview(play)
      session.views[20] = strip
      session.views[21] = play
      sync(selected: 1, hidden: false, accessory: 20)
      window.layoutIfNeeded()
      guard let wrapper = tabs.bottomAccessory?.contentView else {
        fatalError("missing accessory")
      }
      window.makeKey()
      window.check(play.becomeFirstResponder(), "Play could not take focus")
      let scroll = UIScrollView(frame: nav.view.bounds)
      scroll.contentSize = CGSize(width: scroll.bounds.width, height: 3000)
      nav.topViewController?.view.addSubview(scroll)
      tabs.tabBarMinimizeBehavior = .onScrollDown
      for size in [UIContentSizeCategory.large, .accessibilityExtraLarge] {
        window.traitOverrides.preferredContentSizeCategory = size
        for offset in [600, 0] {
          scroll.contentOffset.y = CGFloat(offset)
          window.layoutIfNeeded()
          let trait = play.traitCollection.tabAccessoryEnvironment
          window.check(trait == .inline || trait == .regular, "no mounted trait")
          let expected: UInt16 = trait == .inline ? 0x8000 : 0x4000
          window.check(session.samplePlacement() == expected, "wrong placement")
          window.check(play.isFirstResponder && play.superview === strip, "lost Play")
        }
      }
      let inline = wrapper.traitCollection.tabAccessoryEnvironment == .inline
      let changes: [UITabAccessory.Environment] =
        inline ? [.regular, .inline] : [.inline, .regular]
      for trait in changes {
        let count = session.viewportRequests
        wrapper.traitOverrides.tabAccessoryEnvironment = trait
        window.layoutIfNeeded()
        window.check(play.isFirstResponder, "trait change lost Play")
        window.check(session.viewportRequests > count, "missed accessory trait change")
        window.check(
          session.samplePlacement() == (trait == .inline ? 0x8000 : 0x4000),
          "stale accessory placement")
      }
      session.retireTabBarAccessory(20)
      window.check(session.samplePlacement() == 0, "stale detached trait")
      let count = session.viewportRequests
      wrapper.traitOverrides.tabAccessoryEnvironment = changes[0]
      window.check(session.viewportRequests == count, "observed detached accessory")

      // Isolate the sync notification from UIKit's trait callbacks on mount.
      sync(selected: 1, hidden: false, accessory: 20)
      session.views[22] = UIView(frame: strip.frame)
      window.rootViewController = nil
      let beforeSwap = session.viewportRequests
      sync(selected: 1, hidden: false, accessory: 22)
      window.check(session.viewportRequests > beforeSwap, "missed accessory swap")
    } else {
      print("ACCESSORY_UNAVAILABLE")
    }
    session.detachTabBarHost()
    if window.failures.isEmpty {
      print("TAB_SWITCH_PASSED")
      exit(0)
    }
    for failure in window.failures { fputs("FAIL: \(failure)\n", stderr) }
    exit(2)
  }
}
