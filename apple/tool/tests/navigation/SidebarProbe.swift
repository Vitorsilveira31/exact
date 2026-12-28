@main
@MainActor
struct SidebarProbe {
  static func main() {
    guard #available(iOS 18.0, *) else {
      print("SIDEBAR_SKIPPED")
      exit(0)
    }
    var failures: [String] = []
    func check(_ ok: Bool, _ message: String) { if !ok { failures.append(message) } }

    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 834, height: 1194))
    let owner = UIViewController()
    window.rootViewController = owner
    window.isHidden = false
    let session = SessionView(frame: window.bounds)
    owner.view.addSubview(session)
    session.owner = owner
    let snap = Snapshot()
    session.snapshot = snap
    var tabs: [(node: UInt32, title: String)] = [(3, "Library"), (4, "Review"), (5, "Stats")]
    var adaptive: UInt32 = 1
    var inert: UInt32 = 0
    func show(_ selected: UInt32) {
      let nodes = tabs.map(\.node)
      snap.all = [1, 10, 2] + nodes
      snap.parents = [1: -1, 10: 1, 2: 1]
      snap.kids = [1: [10, 2], 2: nodes]
      snap.itemRows = [:]
      for (index, tab) in tabs.enumerated() {
        snap.parents[tab.node] = 2
        snap.itemRows[tab.node] = ExactSceneTabBarItem(
          node: tab.node, bar: 2, ordinal: UInt32(index),
          flags: (tab.node == selected ? 1 : 0) | (tab.node == inert ? 16 : 0))
        snap.sideTexts.texts[UInt64(tab.node)] = "\(tab.title.utf8.count):\(tab.title)4:star0:"
      }
      snap.tabBarRow = ExactSceneTabBar(
        node: 2, outlet: 10, selected_index: UInt32(nodes.firstIndex(of: selected)!), hidden: 0,
        accessory: 0, item_count: UInt32(nodes.count), adaptive: adaptive)
    }
    /// Selects a tab as a revision does: the stack first, then its page, then the bar.
    func open(_ tab: UInt32, visit: UInt64) -> UINavigationController {
      show(tab)
      prepareTabStack(
        session, 10, [ExactSceneEntry(visit: visit, node: tab * 10, outlet: 10, column: 0)])
      let page = session.controllers[visit] ?? UIViewController()
      session.controllers[visit] = page
      let nav = session.navigation[10]!
      if nav.viewControllers != [page] { nav.setViewControllers([page], animated: false) }
      session.syncTabBarHost()
      return nav
    }
    let library = session.makePrimaryNavigationController(outlet: 10)
    session.controllers[1] = UIViewController()
    library.setViewControllers([session.controllers[1]!], animated: false)
    owner.addChild(library)
    session.addSubview(library.view)
    library.didMove(toParent: owner)
    session.navigation[10] = library
    show(3)
    session.syncTabBarHost()
    guard let bar = owner.children.compactMap({ $0 as? UITabBarController }).first else {
      fputs("FAIL: no tab controller\n", stderr)
      exit(2)
    }
    check(bar.mode == .tabSidebar, "the tabs cannot become a sidebar")
    check(bar.tabs.allSatisfy { $0.preferredPlacement == .fixed }, "UIKit can rearrange the tabs")
    let review = open(4, visit: 2)
    check(review !== library, "Review took the stack of Library")
    let (first, second) = (bar.tabs[0], bar.tabs[1])
    let slots = [library.parent, review.parent]
    func kept(_ change: String) {
      let shown = owner.children.compactMap { $0 as? UITabBarController }.first
      check(shown === bar, "\(change) replaced the tab controller")
      check(
        library.parent === slots[0] && review.parent === slots[1] && slots[1] != nil,
        "\(change) replaced a navigation stack")
      check(bar.selectedTab === second, "\(change) moved the selection")
    }

    // A tab before the others, and a new name.
    tabs = [(6, "Extra"), (3, "Decks"), (4, "Review"), (5, "Stats")]
    show(4)
    session.syncTabBarHost()
    kept("an insertion")
    check(
      bar.tabs.map(\.title) == ["Extra", "Decks", "Review", "Stats"] && bar.tabs[1] === first,
      "the tabs are \(bar.tabs.map(\.title))")

    // Another order.
    tabs = [(4, "Review"), (3, "Decks"), (5, "Stats"), (6, "Extra")]
    show(4)
    session.syncTabBarHost()
    kept("another order")
    check(bar.tabs.first === second && bar.tabs[1] === first, "the order did not change")

    // An inert tab keeps its place and its stack. Only what UIKit draws for it is hidden, also
    // after another tab takes its place.
    func hidden() -> [String] {
      window.layoutIfNeeded()
      return bar.tabs.filter { tab in
        var rest = TabBarHost.attached(to: session)!.shownChrome()
        while let view = rest.popLast() {
          let off = view.accessibilityElementsHidden && !view.isUserInteractionEnabled
          if off, tab.frame(in: view)?.integral == view.bounds.integral { return true }
          rest += view.subviews
        }
        return false
      }.map(\.title)
    }
    inert = 5
    show(4)
    session.syncTabBarHost()
    kept("an inert tab")
    check(hidden() == ["Stats"], "an inert Stats hides \(hidden())")
    let namesake = UIButton(frame: CGRect(x: 0, y: 200, width: 44, height: 44))
    namesake.accessibilityLabel = "Stats"
    bar.view.addSubview(namesake)
    _ = TabBarHost.attached(to: session)!.accessibleChrome()
    check(
      namesake.isUserInteractionEnabled && !namesake.accessibilityElementsHidden,
      "a button with the name of an inert tab is hidden")
    namesake.removeFromSuperview()
    tabs.swapAt(1, 2)
    show(4)
    session.syncTabBarHost()
    check(hidden() == ["Stats"], "an inert Stats in another place hides \(hidden())")
    inert = 0
    show(4)
    session.syncTabBarHost()
    kept("a tab that is not inert any more")
    check(hidden().isEmpty, "\(hidden()) stays hidden")
    tabs.swapAt(1, 2)

    // A person's bar and sidebar, and a window that gets narrow and wide.
    for hidden in [false, true, false] {
      bar.sidebar.isHidden = hidden
      kept("the sidebar")
    }
    inert = 5
    for width in [UIUserInterfaceSizeClass.compact, .regular] {
      show(4)
      owner.traitOverrides.horizontalSizeClass = width
      window.layoutIfNeeded()
      session.syncTabBarHost()
      kept("another width")
      check(hidden() == ["Stats"], "an inert Stats in another bar hides \(hidden())")
    }

    // A tab opens for the first time in the revision that moves it and adds a tab beside it.
    tabs = [(7, "Notes"), (5, "Stats"), (4, "Review"), (3, "Decks"), (6, "Extra")]
    inert = 6
    let stats = open(5, visit: 3)
    check(hidden() == ["Extra"], "an inert new tab hides \(hidden())")
    inert = 0
    check(
      stats !== review && stats !== library && library.parent === slots[0]
        && review.parent === slots[1] && review.viewControllers.count == 1,
      "Stats took over the stack of another tab")

    // A tab that goes takes its own stack alone.
    tabs.removeAll { $0.node == 3 }
    check(open(4, visit: 2) === review, "Review lost its stack")
    check(library.parent == nil && library.delegate == nil, "the stack of a removed tab stays")
    check(stats.parent != nil, "Stats lost its stack")

    // A new tab opens in the revision that adds it.
    tabs.insert((8, "Today"), at: 0)
    let today = open(8, visit: 4)
    check(
      today !== review && review.parent === slots[1] && review.viewControllers.count == 1,
      "a new tab took over the stack of Review")
    check(
      today.parent === bar.selectedTab?.viewController && today.viewControllers.count == 1,
      "a new tab opened without its page")

    // The app takes the sidebar back, and offers it again beside another tab.
    adaptive = 0
    show(4)
    session.syncTabBarHost()
    check(bar.mode == .tabBar, "the sidebar stays without the app's word")
    let last = open(4, visit: 2)
    let slot = last.parent
    adaptive = 1
    tabs.removeAll { $0.node == 8 }
    show(4)
    session.syncTabBarHost()
    check(bar.mode == .tabSidebar && last.parent === slot, "the new sidebar replaced a stack")
    session.detachTabBarHost()

    for failure in failures { fputs("FAIL: \(failure)\n", stderr) }
    if failures.isEmpty { print("SIDEBAR_PASSED") }
    exit(failures.isEmpty ? 0 : 2)
  }
}
