func exact_session_url(_ raw: UnsafeMutableRawPointer, _ length: UnsafeMutablePointer<Int>)
  -> UnsafePointer<UInt8>?
{
  let path: StaticString =
    Unmanaged<SessionView>.fromOpaque(raw).takeUnretainedValue().snapshot!.entries.isEmpty
    ? "/deck/42" : "/new"
  length.pointee = path.utf8CodeUnitCount
  return path.utf8Start
}

extension ExactSceneNode {
  var height: Float { 44 }
}

@MainActor final class ContentPane: UIViewController {
  weak var host: SessionView?
  let root: UInt32
  let generation: UInt32
  init(
    _ host: SessionView, _ root: UInt32, _ generation: UInt32,
    mounted: @escaping @MainActor (SessionView, UInt32) -> UIView?
  ) {
    (self.host, self.root, self.generation) = (host, root, generation)
    super.init(nibName: nil, bundle: nil)
  }
  required init?(coder: NSCoder) { nil }
  func report() {}
  func releaseOwner() {}
}

extension SessionView {
  func paintChildren(_ id: UInt32, in scene: Snapshot) -> [UInt32] { scene.children(id) }
  func mount(
    _ id: UInt32, ordering: Bool, tail: Bool, framing: Bool,
    lastView: inout [ObjectIdentifier: UIView], lastLayer: inout [ObjectIdentifier: CALayer]
  ) {}
  func testIdentifier(_ id: UInt32) -> String? { "node-\(id)" }
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
}

extension Snapshot {
  var entries: [ExactSceneEntry] { inertNodes.contains(13) ? [ExactSceneEntry()] : [] }
}

extension ExactSceneEntry {
  var modal_group: UInt32 { 1 }
}

// A command-line simulator probe has no render server frame to snapshot.
private final class SlotView: UIView {
  override func snapshotView(afterScreenUpdates: Bool) -> UIView? { UIView() }
}

private final class ForwardingSlot: UIViewController {
  override func loadView() { view = SlotView() }
}
@MainActor func makeTabSlot(_ host: SessionView) -> UIViewController { ForwardingSlot() }

@main
@MainActor
struct SidebarProbe {
  static func main() {
    guard #available(iOS 18.0, *) else {
      fputs("The sidebar test requires iPadOS 18 or later.\n", stderr)
      exit(2)
    }
    guard UIDevice.current.userInterfaceIdiom == .pad else {
      fputs("The sidebar test requires an iPad simulator.\n", stderr)
      exit(2)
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
    var search: UInt32 = 0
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
          flags: (tab.node == selected ? 1 : 0) | (tab.node == inert ? 16 : 0)
            | (tab.node == search ? 4 : 0))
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

    snap.names = [3: "Shared", 5: "Shared"]
    for searchNode: UInt32 in [0, 6] {
      search = searchNode
      if search != 0 { tabs.swapAt(0, 3) }
      for sidebar in [false, true] {
        bar.sidebar.isHidden = !sidebar
        for off: UInt32 in [3, 5, 5, 3] {
          inert = off
          tabs.swapAt(1, 2)
          show(4)
          session.syncTabBarHost()
          window.layoutIfNeeded()
          let host = TabBarHost.attached(to: session)!
          _ = host.accessibleChrome()
          var rest = host.shownChrome()
          var checked = Set<UInt32>()
          while let view = rest.popLast() {
            rest += view.subviews
            guard let label = view as? UILabel,
              let tab = tabs.first(where: { $0.title == label.text }),
              snap.names[tab.node] != nil,
              let cell = sequence(first: view, next: \.superview).first(where: {
                $0 is UICollectionViewCell
              })
            else { continue }
            checked.insert(tab.node)
            let hidden = tab.node == off
            check(
              cell.accessibilityElementsHidden == hidden && cell.isUserInteractionEnabled != hidden,
              "shared name on \(tab.title), inert \(off), sidebar \(sidebar), search \(search)")
          }
          check(checked == [3, 5], "missing tabs with a shared name")
        }
      }
    }
    search = 0
    snap.names = [:]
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
      today.parent?.parent === bar.selectedTab?.viewController && today.viewControllers.count == 1,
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
    snap.kids[1] = [10, 9, 2]
    snap.kids[9] = [11]
    snap.kids[11] = [12, 13]
    func item(_ id: UInt32, _ flags: UInt32, _ title: String, _ path: String = "") {
      snap.itemRows[id] = ExactSceneTabBarItem(node: id, bar: 2, ordinal: 0, flags: flags)
      snap.sideTexts.texts[UInt64(id)] = "\(title.utf8.count):\(title)\(path.utf8.count):\(path)0:"
    }
    item(11, 192, "Favorites")
    item(12, 256, "Birds", "/deck/42")
    item(13, 768, "New Deck")
    session.syncTabBarHost()
    if let group = bar.tabs.last as? UITabGroup, let deck = group.children.first {
      check(
        group.sidebarAppearance == .rootSection && group.title == "Favorites", "missing heading")
      if #available(iOS 26.1, *) {
        check(group.isCollapsedByDefault, "missing initial collapse")
        group.isCollapsedByDefault = false
      }
      check(
        second.viewController is ForwardingSlot && group.viewController is ForwardingSlot,
        "missing forwarding slot")
      let host = TabBarHost.attached(to: session)!
      check(
        deck.accessibilityIdentifier == "node-12"
          && group.sidebarActions.first?.accessibilityIdentifier == "node-13", "missing identifiers"
      )
      let deadline = Date().addingTimeInterval(5)
      while slot?.view.window == nil && Date() < deadline {
        RunLoop.main.run(mode: .default, before: deadline)
      }
      let other = host.slotControllers.first { $0 !== slot }!
      let preview = host.crossfadePreview(
        from: group.viewController, to: other.parent,
        previous: slot!, destination: other)
      check(preview?.superview === slot?.view, "missing crossfade preview")
      preview?.removeFromSuperview()
      session.frame.size.height -= 300
      keyboardTop = session.frame.maxY
      session.frame.size.width -= 80
      host.layout(on: session)
      window.layoutIfNeeded()
      host.layout(on: session)
      check(
        last.view.frame.height == slot!.view.bounds.height - host.underKeyboard
          && host.underKeyboard > 0, "wrong keyboard height")
      keyboardTop = nil
      session.frame = window.bounds
      host.layout(on: session)
      session.pressedNodes = []
      snap.inertNodes.insert(12)
      session.syncTabBarHost()
      _ = bar.delegate?.tabBarController?(bar, shouldSelectTab: deck)
      check(session.pressedNodes.isEmpty, "inert link opened")
      if #available(iOS 18.4, *) { check(!deck.isEnabled, "inert link looks enabled") }
      snap.inertNodes.remove(12)
      session.syncTabBarHost()
      _ = bar.delegate?.tabBarController?(bar, shouldSelectTab: deck)
      check(session.pressedNodes == [12], "favorite did not follow its link")
      snap.kids[11] = [14, 12, 13]
      item(14, 256, "Trees", "/deck/21")
      item(12, 256, "Bird calls", "/deck/42")
      session.syncTabBarHost()
      check(bar.selectedViewController === slot?.parent, "deck has no content")
      check(
        bar.selectedTab === deck && bar.tabs.last === group && group.children.last === deck
          && deck.title == "Bird calls",
        "favorite lost identity")
      if #available(iOS 26.1, *) {
        check(!group.isCollapsedByDefault, "reset user disclosure")
      }
      check(group.sidebarActions.count == 1, "missing section action")
      if let action = group.sidebarActions.first {
        let button = UIButton(primaryAction: action)
        button.sendActions(for: .primaryActionTriggered)
        snap.inertNodes.insert(13)
        session.syncTabBarHost()
        check(bar.selectedTab === deck && last.parent === slot, "modal changed favorite")
        button.sendActions(for: .primaryActionTriggered)
        check(session.pressedNodes == [12, 13], "covered action fired")
        snap.inertNodes.remove(13)
        item(13, 770, "New Deck")
        session.syncTabBarHost()
        button.sendActions(for: .primaryActionTriggered)
        check(session.pressedNodes == [12, 13], "disabled action fired")
      }
      check(session.pressedNodes == [12, 13] && last.parent === slot, "action changed the stack")
      let allowed = host.tabBarController(bar, shouldSelectTab: second)
      if allowed { bar.selectedTab = second }
      check(!allowed || slot?.parent === bar.selectedViewController, "root shows empty content")
      var reconciled = false
      DispatchQueue.main.async { reconciled = true }
      let limit = Date().addingTimeInterval(5)
      while !reconciled && Date() < limit { RunLoop.main.run(mode: .default, before: limit) }
      check(
        bar.selectedTab === deck && slot?.parent === group.viewController,
        "unchanged route lost favorite")
      snap.kids[9] = []
      session.syncTabBarHost()
      check(
        bar.selectedTab === second && slot?.parent === bar.selectedViewController,
        "lost the root page")
    } else {
      check(false, "missing Favorites")
    }
    item(15, 4096, "")
    func supplement(_ present: Bool) {
      snap.kids[9] = present ? [15] : []
      session.syncTabBarHost()
      window.layoutIfNeeded()
    }
    bar.sidebar.isHidden = false
    supplement(true)
    check(sidebarParent(session, 15)?.isHidden == false, "missing pinned toolbar")
    bar.sidebar.isHidden = true
    window.layoutIfNeeded()
    check(sidebarParent(session, 15)?.isHidden == true, "closed sidebar kept the toolbar")
    bar.sidebar.isHidden = false
    snap.tabBarRow?.hidden = 1
    supplement(true)
    check(sidebarParent(session, 15)?.isHidden == false, "hiding the bar hid the open sidebar")
    let nav = session.navigation.removeValue(forKey: 10)
    supplement(true)
    check(
      bar.view.isHidden && sidebarParent(session, 15)?.isHidden == true
        && hiddenSidebarRoots(session) == [15], "hidden controller accepts sidebar input")
    session.navigation[10] = nav
    snap.tabBarRow?.hidden = 0
    supplement(true)
    owner.traitOverrides.horizontalSizeClass = .compact
    window.layoutIfNeeded()
    check(sidebarParent(session, 15)?.isHidden == true, "compact toolbar stays visible")
    check(hiddenSidebarRoots(session)?.contains(15) == true, "compact toolbar accepts commands")
    owner.traitOverrides.horizontalSizeClass = .regular
    window.layoutIfNeeded()
    check(sidebarParent(session, 15)?.isHidden == false, "toolbar stayed hidden after widening")
    supplement(false)
    check(
      sidebarParent(session, 15) == nil && bar.sidebar.bottomBarView == nil, "removed toolbar stays"
    )
    bar.traitOverrides.userInterfaceIdiom = .phone
    window.layoutIfNeeded()
    supplement(true)
    check(
      sidebarParent(session, 15) == nil && bar.sidebar.bottomBarView == nil,
      "phone mounted a toolbar")
    check(
      skipSidebarMount(session, 15) && hiddenSidebarRoots(session) == [15], "phone exposed Account")
    snap.parents[16] = 15
    snap.parents[17] = 16
    session.views[16] = UIView()
    let child = UIScrollView()
    session.views[17] = child
    session.views[16]?.addSubview(child)
    check(skipSidebarMount(session, 17) && child.superview == nil, "mounted through painted box")
    bar.traitOverrides.userInterfaceIdiom = .pad
    window.layoutIfNeeded()
    supplement(true)
    session.detachTabBarHost()
    check(
      sidebarParent(session, 15) == nil && bar.sidebar.bottomBarView == nil,
      "detached toolbar stays")

    for failure in failures { fputs("FAIL: \(failure)\n", stderr) }
    if failures.isEmpty { print("SIDEBAR_PASSED") }
    exit(failures.isEmpty ? 0 : 2)
  }
}
