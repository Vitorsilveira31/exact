import UIKit

@MainActor var shownInSheet = true
@MainActor func groundEntry(_ host: SessionView, _ id: UInt32) -> ExactSceneEntry? {
  ExactSceneEntry(visit: 2, node: id, outlet: 1, column: 0, modal_group: shownInSheet ? 1 : 0)
}

// The harness links Chrome without the rest of the text presenter.
func textWeight(_ value: UInt32) -> UIFont.Weight {
  value == 500 ? .medium : .bold
}

@MainActor
func projectNativeNavigationItem(_ session: SessionView, _ controller: UIViewController) {
  if controller === session.controllers[3] { session.projectedModal = controller }
  guard controller === session.controllers[2] else { return }
  let item = controller.navigationItem
  if let module = session.moduleItem { item.rightBarButtonItem = module }
  session.projectedTint = item.rightBarButtonItem?.tintColor?.resolvedColor(
    with: UITraitCollection(userInterfaceStyle: .light))
  session.projectedBadge = item.leftBarButtonItem?.image != nil
  item.standardAppearance?.shadowColor = .magenta
  if #available(iOS 26, *) {
    session.projectedSubtitles.append(controller.navigationItem.subtitle)
  } else {
    session.projectedSubtitles.append(nil)
  }
  session.projectedButton = item.leftBarButtonItem?.title
}

private final class PushNavigation: UINavigationController {
  var calls: [String] = []
  override func pushViewController(_ page: UIViewController, animated: Bool) {
    calls.append("push \(page.title ?? "") \(animated)")
  }
  override func setNavigationBarHidden(_ hidden: Bool, animated: Bool) {
    calls.append("hidden \(hidden) \(animated)")
    super.setNavigationBarHidden(hidden, animated: animated)
  }
}

extension ChromeBarItemsMain {
  static func checkRouteChanges(_ session: SessionView, _ snap: Snapshot, _ item: UINavigationItem)
  {
    func projected(_ subtitle: String) -> Bool {
      if #available(iOS 26, *) { return session.projectedSubtitles == [subtitle] }
      return session.projectedSubtitles == [nil]
    }
    let entries = session.entriesByOutlet[1]
    let button = UInt64(SceneTable.chromeitem.rawValue) << 32 | 22
    let previous = snap.store.texts[button]
    let subtitle = snap.subtitles[31]
    session.projectedSubtitles.removeAll()
    let nav = session.navigation[1]!
    let stack = nav.viewControllers
    let edge = nav.navigationBar.scrollEdgeAppearance
    nav.setViewControllers([stack[0]], animated: false)
    check(stack[1].navigationController == nil, "inactive tab stayed attached")
    session.refreshChromeTitles(nil)
    check(session.projectedSubtitles.isEmpty, "module received a detached controller")
    check(
      item.scrollEdgeAppearance?.backgroundEffect != nil
        && item.scrollEdgeAppearance?.shadowColor == .systemOrange,
      "detachment before projection lost bar material")
    nav.setViewControllers(stack, animated: false)
    session.applyNavigationChrome(changed: true, coverage: [])
    session.projectedSubtitles.removeAll()
    nav.setViewControllers([stack[0]], animated: false)
    snap.subtitles[31] = "While searching"
    session.refreshChromeTitles([31])
    session.refreshChromeTitles(nil, restored: nav)
    check(session.projectedSubtitles.isEmpty, "search notified a detached page")
    nav.setViewControllers(stack, animated: false)
    session.refreshChromeTitles(nil, restored: UINavigationController())
    check(session.projectedSubtitles.isEmpty, "another bar consumed the deferred title")
    session.refreshChromeTitles(nil, restored: nav)
    session.refreshChromeTitles(nil, restored: nav)
    check(
      projected("While searching"), "search lost the deferred subtitle or repeated its callback")
    check(item.standardAppearance?.shadowColor == .magenta, "search lost module appearance")
    session.projectedSubtitles.removeAll()
    session.entriesByOutlet[1]?.removeLast()
    session.applyNavigationChrome(changed: true, coverage: [])
    snap.subtitles[31] = "Retained"
    snap.store.texts[button] = "4:Done0:4:Done"
    session.applyNavigationChrome(changed: false, coverage: [], itemRoutes: [20], touched: [31])
    check(session.projectedSubtitles.isEmpty, "module received an inactive route")
    nav.setViewControllers([stack[0]], animated: false)
    let changed = edge!.copy()
    changed.shadowColor = .systemIndigo
    nav.navigationBar.scrollEdgeAppearance = changed
    session.refreshChromeTitles(nil)
    check(
      item.scrollEdgeAppearance?.backgroundEffect != nil
        && item.scrollEdgeAppearance?.shadowColor == .systemOrange,
      "detached title lost its bar material")
    nav.setViewControllers(stack, animated: false)
    session.entriesByOutlet[1] = entries
    session.applyNavigationChrome(changed: true, coverage: [])
    check(
      projected("Retained") && session.projectedButton == "Done",
      "reactivated route mixed revisions")
    check(
      item.scrollEdgeAppearance?.backgroundEffect != nil
        && item.scrollEdgeAppearance?.shadowColor == .systemIndigo,
      "reactivated title missed the new bar material")
    nav.navigationBar.scrollEdgeAppearance = edge

    let beforeRetag = item.leftBarButtonItem?.primaryAction
    let headerItems = snap.kids[21]!
    func retag(_ route: UInt32) {
      session.entriesByOutlet[1]![1].node = route
      snap.entries[1].node = route
      snap.chromes[route] = snap.chromes[20]
      snap.chromes[route]?.node = route
      for id in headerItems { snap.chromeItems[id]?.route = route }
      session.applyNavigationChrome(changed: true, coverage: [])
    }
    retag(40)
    beforeRetag?.performWithSender(nil, target: nil)
    check(beforeRetag != nil && session.pressed.isEmpty, "retag kept the old route action")
    item.leftBarButtonItem?.primaryAction?.performWithSender(nil, target: nil)
    check(session.pressed.map(\.0) == [22], "retag lost the current button action")
    session.pressed.removeAll()
    retag(20)
    snap.chromes[40] = nil

    beforeRetag?.performWithSender(nil, target: nil)
    check(session.pressed.isEmpty, "returning to a route revived a stale action")
    let previousButton = item.leftBarButtonItem!
    snap.store.texts[button] = "6:Delete0:6:Delete"
    session.applyNavigationChrome(changed: false, coverage: [], itemRoutes: [20])
    previousButton.primaryAction?.performWithSender(nil, target: nil)
    check(session.pressed.isEmpty, "replaced action reached a button on the same route")
    check(item.leftBarButtonItem?.title == "Delete", "replacement lost its current title")
    item.leftBarButtonItem?.primaryAction?.performWithSender(nil, target: nil)
    check(session.pressed.map(\.0) == [22], "replacement lost its current action")
    session.pressed.removeAll()

    let key = UInt64(7) << 32 | 22
    let removal = ExactSceneRemoval(table: SceneTable.node.rawValue, key: key)
    let explicit = ExactSceneRemoval(table: SceneTable.chromeitem.rawValue, key: 22)
    let routes = session.chromeItemRoutes([removal], [])
    check(
      routes == [20] && session.chromeItemRoutes([explicit], []) == routes,
      "removed button lost its route")
    let stale = item.leftBarButtonItem?.primaryAction
    var moved = snap.chromeItems[22]!
    moved.route = 10
    moved.header = 11
    let affected = session.chromeItemRoutes([], [moved])
    check(affected == [10, 20], "button move missed a route")
    let original = snap.chromeItems[22]
    snap.chromeItems[22] = moved
    stale?.performWithSender(nil, target: nil)
    check(session.pressed.isEmpty, "old route dispatched a moved button")
    snap.kids[11] = [22]
    snap.chromes[10] = ExactSceneChrome(
      node: 10, bar: 0, mode: 0, title_mode: 0, scroll: 0, header: 11)
    snap.subtitles[31] = "Moved"
    session.projectedSubtitles.removeAll()
    session.applyNavigationChrome(changed: false, coverage: [], itemRoutes: affected, touched: [31])
    check(
      projected("Moved") && session.projectedButton == nil
        && item.leftBarButtonItem == nil, "old route kept a moved button")
    stale?.performWithSender(nil, target: nil)
    check(stale != nil && session.pressed.isEmpty, "retired route dispatched a moved button")
    session.controllers[1]?.navigationItem.leftBarButtonItem?.primaryAction?.performWithSender(
      nil, target: nil)
    check(session.pressed.count == 1 && session.pressed[0].0 == 22, "new route lost a moved button")
    session.pressed.removeAll()
    snap.chromeItems[22] = original
    snap.kids[11] = nil
    snap.chromes[10] = nil
    session.applyNavigationChrome(changed: false, coverage: [], itemRoutes: affected)

    let kids = snap.kids[21]
    let row = snap.chromeItems.removeValue(forKey: 22)
    snap.kids[21]?.removeAll { $0 == 22 }
    snap.subtitles[31] = "Removed"
    session.projectedSubtitles.removeAll()
    session.applyNavigationChrome(
      changed: false, coverage: [], itemRoutes: routes,
      nodesRemoved: true, touched: [31])
    check(
      projected("Removed") && session.projectedButton == nil
        && item.leftBarButtonItem == nil && session.projectedBarItems[22] == nil,
      "removed button survived its node")

    snap.kids[21] = kids
    snap.chromeItems[22] = row
    snap.store.texts[button] = previous
    snap.subtitles[31] = subtitle
    session.applyNavigationChrome(changed: true, coverage: [])
  }

  static func checkGround(_ session: SessionView, _ snap: Snapshot, _ item: UINavigationItem) {
    let own = snap.chromes[20]!
    let page = session.controllers[2]!
    let bar = page.navigationController!.navigationBar
    let paper = page.view.backgroundColor
    let (standard, edge) = (bar.standardAppearance, bar.scrollEdgeAppearance)
    let material = standard.copy()
    material.backgroundEffect = UIBlurEffect(style: .systemMaterial)
    bar.standardAppearance = material
    bar.scrollEdgeAppearance = nil
    func faces(_ colour: UIColor, _ style: UIUserInterfaceStyle = .light)
      -> [UINavigationBarAppearance?]
    {
      session.overrideUserInterfaceStyle = style
      if #available(iOS 17, *) { session.updateTraitsIfNeeded() }
      page.view.backgroundColor = colour
      session.refreshBarGround(page, 20)
      return [
        item.standardAppearance, item.compactAppearance, item.scrollEdgeAppearance,
        item.compactScrollEdgeAppearance,
      ]
    }
    func white(_ face: UINavigationBarAppearance?) -> CGFloat? {
      var white: CGFloat = -1
      let ink = face?.titleTextAttributes[.foregroundColor] as? UIColor
      ink?.getWhite(&white, alpha: nil)
      return ink == nil || ink == .label ? nil : white
    }
    let black = faces(.black)
    var onPage = [2, 3]
    if #available(iOS 26, *) { onPage = [0, 1, 2, 3] }
    check(
      black.indices.allSatisfy { white(black[$0]) == (onPage.contains($0) ? 1 : nil) },
      "a dark sheet must have a light title")
    check(
      black[0]?.backgroundEffect != nil && black[2]?.backgroundEffect == nil,
      "a light title must keep the bar clear at the top")
    check(faces(.red).allSatisfy { $0 == nil }, "a readable title must keep the system's colour")
    check(faces(.black, .dark).allSatisfy { $0 == nil }, "a dark bar already has a light title")
    let paperWhite = faces(.white, .dark)
    check(onPage.allSatisfy { white(paperWhite[$0]) == 0 }, "a light sheet needs a dark title")
    for system in [UIColor.systemBackground, .systemGroupedBackground, .clear] {
      check(faces(system).allSatisfy { $0 == nil }, "a system sheet must keep the system's bar")
    }
    snap.chromes[20]?.title_mode = 0
    snap.chromes[20]?.mode = 4
    for (colour, ink) in [(UIColor.black, CGFloat(1)), (.red, nil)] as [(UIColor, CGFloat?)] {
      check(
        faces(colour).allSatisfy { $0?.backgroundColor == colour && white($0) == ink },
        "an opaque bar must take the sheet's colour")
    }
    check(
      faces(.black, .dark).allSatisfy { $0?.backgroundColor == .black && white($0) == nil },
      "an opaque bar kept the title of the other scheme")
    shownInSheet = false
    check(
      faces(.black).allSatisfy { $0?.backgroundColor != .black },
      "a page outside a sheet coloured its bar")
    check(
      faces(.black).allSatisfy { white($0) == nil },
      "an opaque bar outside a sheet has the system's title")
    if #available(iOS 26, *) {
      // UIKit draws a large title over the page and not over the bar.
      snap.chromes[20]?.title_mode = 1
      _ = faces(.red)
      check(white(faces(.black)[2]) == 1, "a dark page must have a light large title")
      snap.chromes[20]?.title_mode = 0
    }
    snap.chromes[20]?.mode = own.mode
    _ = faces(.red)
    let pushed = faces(.black)
    check(
      onPage.allSatisfy { white(pushed[$0]) == 1 }, "a dark pushed page must have a light title")
    shownInSheet = true
    snap.chromes[20] = own
    _ = faces(paper ?? .clear, .unspecified)
    page.view.backgroundColor = paper
    bar.standardAppearance = standard
    bar.scrollEdgeAppearance = edge
    session.applyNavigationChrome(changed: true, coverage: [])
  }

  static func checkSchemes(_ session: SessionView, _ snap: Snapshot, _ item: UINavigationItem) {
    let page = session.controllers[2]!
    let nav = page.navigationController!
    let below = nav.viewControllers[0]
    let entries = session.entriesByOutlet[1]!
    let tags = (below.view.tag, page.view.tag)
    (below.view.tag, page.view.tag) = (10, 20)
    snap.kids[5] = [10, 20]
    func style(_ schemes: [UInt32: SceneScopeScheme]) -> UIUserInterfaceStyle {
      snap.schemes = schemes
      refreshBarScheme(session, entries[1])
      check(
        page.view.overrideUserInterfaceStyle == nav.view.overrideUserInterfaceStyle,
        "the page behind a bar must have the scheme of the bar")
      return nav.view.overrideUserInterfaceStyle
    }
    check(style([20: .dark]) == .dark, "a bar must take the scheme of its page")
    check(style([5: .dark, 20: .inherit]) == .dark, "a bar missed a scheme around its page")
    check(style([5: .dark, 20: .light]) == .light, "a bar must take the nearest scheme")
    let app = UIView()
    func hides(_ colour: UIColor) -> Bool {
      app.backgroundColor = colour
      return hidesTitle(session, page.view, app)
    }
    let grey = UIColor(white: 0.467, alpha: 1)
    let navy = UIColor(red: 0.05, green: 0.1, blue: 0.4, alpha: 1)
    check(hides(.black) && hides(navy), "a dark title must not be on a dark background")
    check(!hides(.white), "a readable title hid the background of the app")
    check(!hides(grey), "a title readable on grey hid the background of the app")
    check(style([20: .dark]) == .dark, "a bar must follow a change of its page")
    check(
      badgeTraits(session, 20).userInterfaceStyle == .dark,
      "a badge must take the scheme of its page")
    check(hides(.white) && !hides(navy), "a light title must not be on a light background")
    check(!hides(grey), "a title readable on grey hid the background of the app")
    // White on #949494 is just above 3:1. One step lighter falls below it.
    check(!hides(UIColor(white: 148.0 / 255, alpha: 1)), "a readable grey lost its white title")
    check(hides(UIColor(white: 149.0 / 255, alpha: 1)), "a white title needs 3:1 contrast")
    check(style([10: .dark]) == .unspecified, "a bar kept a scheme that its page dropped")
    check(!hides(.black), "a page without a scheme hid the background of the app")

    snap.schemes = [10: .light, 20: .dark]
    refreshBarScheme(session, entries[0])
    check(
      nav.view.overrideUserInterfaceStyle == .unspecified, "a page below the top changed the bar")
    followShownPage(session, nav, below)
    check(
      nav.view.overrideUserInterfaceStyle == .light
        && page.view.overrideUserInterfaceStyle == .unspecified,
      "Back must show the scheme of the page below")

    let stack = nav as! BarNavigation
    let swipe = BackTransition(from: page, to: below, interactive: true)
    stack.swipe = swipe
    let outer = (stack.view.superview ?? session).traitCollection.userInterfaceStyle
    snap.schemes = [10: outer == .dark ? .light : .dark]
    followShownPage(session, nav, below)
    check(page.view.overrideUserInterfaceStyle == outer, "the departing page changed colours")
    swipe.isCancelled = true
    swipe.complete()
    check(
      page.view.overrideUserInterfaceStyle == .unspecified, "the departing page kept its override")
    check(
      nav.view.overrideUserInterfaceStyle == .unspecified, "a cancelled swipe kept the next scheme")
    stack.swipe = nil
    snap.schemes = [10: .light, 20: .dark]
    followShownPage(session, nav, below)

    // The bar shows another page now, but the title is for this one.
    let paper = page.view.backgroundColor
    page.view.backgroundColor = .black
    session.refreshBarGround(page, 20)
    check(item.scrollEdgeAppearance == nil, "a dark page corrected the title of its dark bar")
    snap.schemes = [10: .dark]
    followShownPage(session, nav, below)
    session.refreshBarGround(page, 20)
    check(
      item.scrollEdgeAppearance?.titleTextAttributes[.foregroundColor] != nil,
      "a title took the scheme of another page")
    page.view.backgroundColor = paper
    check(style([:]) == .unspecified, "a bar kept a removed scheme")
    below.view.overrideUserInterfaceStyle = .unspecified
    session.refreshBarGround(page, 20)
    (below.view.tag, page.view.tag) = tags
    snap.kids[5] = nil
  }

  static func checkStatusBar(_ session: SessionView) {
    let stack = session.controllers[2]!.navigationController!.view!
    let screen = ScreenController()
    screen.soleSession = session
    let (frame, parent) = (session.frame, stack.superview)
    session.addSubview(stack)
    func style(_ ground: UIColor, _ page: UIUserInterfaceStyle) -> UIStatusBarStyle {
      screen.view.backgroundColor = ground
      stack.overrideUserInterfaceStyle = page
      return screen.preferredStatusBarStyle
    }
    session.frame.origin.y = 62
    screen.clock = .lightContent
    check(style(.white, .dark) == .lightContent, "the bar overrode the window clock")
    screen.clock = .default
    if #available(iOS 27, *) {
      print("CHROME_AUTOMATIC_CLOCK")
      check(style(.white, .dark) == .default, "the bar disabled automatic clock contrast")
    } else {
      check(style(.white, .dark) == .darkContent, "a dark page hid the clock on a light strip")
      check(style(.black, .light) == .lightContent, "a light page hid the clock on a dark strip")
    }
    check(style(.black, .unspecified) == .default, "a page without a scheme changed the clock")
    stack.removeFromSuperview()
    check(style(.white, .dark) == .default, "a sheet changed the clock behind it")
    session.addSubview(stack)
    session.frame.origin.y = 0
    check(style(.white, .dark) == .default, "a page behind the clock lost its own clock")
    stack.overrideUserInterfaceStyle = .unspecified
    stack.removeFromSuperview()
    parent?.addSubview(stack)
    session.frame = frame
  }

  static func checkBackground(_ session: SessionView, _ snap: Snapshot, _ item: UINavigationItem) {
    let scroll = UIScrollView()
    let own = snap.chromes[20]!
    session.views[77] = scroll
    snap.chromes[20]?.scroll = 77
    func faces(_ mode: UInt32) -> [UINavigationBarAppearance?] {
      snap.chromes[20]?.mode = mode
      session.applyNavigationChrome(changed: true, coverage: [])
      return [
        item.standardAppearance, item.compactAppearance, item.scrollEdgeAppearance,
        item.compactScrollEdgeAppearance,
      ]
    }
    func dimmed() -> Bool {
      if #available(iOS 26, *) { return !scroll.topEdgeEffect.isHidden }
      return true
    }
    check(
      faces(3).allSatisfy {
        $0 != nil && $0?.backgroundEffect == nil && $0?.backgroundColor == nil
      },
      "a clear bar must keep no background")
    if #available(iOS 26, *) { check(!dimmed(), "a clear bar must not dim the page") }
    snap.chromes[20]?.title_mode = 0
    check(
      faces(4).allSatisfy { $0?.backgroundColor == .systemBackground },
      "an opaque bar must cover the page at every position")
    if #available(iOS 26, *) {
      snap.chromes[20]?.title_mode = 1
      let large = faces(4)
      check(
        large[0]?.backgroundColor == .systemBackground && large[2] == nil,
        "an opaque bar must not cover a large title")
    }
    check(dimmed(), "another bar must dim the page again")
    _ = faces(3)
    let transparent = faces(2)
    check(
      transparent[0] == nil && transparent[2]?.backgroundEffect == nil && dimmed(),
      "a transparent bar must be clear at the top only")
    check(faces(0).allSatisfy { $0 == nil }, "an automatic bar must keep no appearance of its own")
    snap.chromes[20] = own
    session.views[77] = nil
    session.applyNavigationChrome(changed: true, coverage: [])
  }

  static func checkButtonOwners() {
    let session = SessionView()
    let scene = Snapshot()
    session.snapshot = scene
    let a = UIViewController()
    let b = UIViewController()
    let nav = UINavigationController()
    session.navigation[1] = nav
    session.controllers = [1: a, 2: b, 3: UIViewController()]
    func show(_ visits: [UInt64], swapped: Bool = false) {
      scene.entries = [
        ExactSceneEntry(visit: 1, node: swapped ? 30 : 20, outlet: 1, column: 0),
        ExactSceneEntry(visit: 2, node: swapped ? 20 : 30, outlet: 1, column: 0),
        ExactSceneEntry(visit: 3, node: 40, outlet: 1, column: 0),
      ]
      session.entriesByOutlet[1] = visits.map { scene.entries[Int($0) - 1] }
      nav.setViewControllers(visits.map { session.controllers[$0]! }, animated: false)
      session.applyNavigationChrome(changed: true, coverage: [])
      session.pressed.removeAll()
    }
    func button(_ id: UInt32, on route: UInt32, title: String) {
      let header = route + 1
      scene.kids[header] = [id]
      scene.chromes[route] = ExactSceneChrome(
        node: route, bar: 0, mode: 0, title_mode: 0, scroll: 0, header: header)
      scene.chromeItems[id] = ExactSceneChromeItem(
        node: id, route: route, header: header, ordinal: 0, flags: 0)
      scene.store.texts[UInt64(SceneTable.chromeitem.rawValue) << 32 | UInt64(id)] =
        "\(title.utf8.count):\(title)0:0:"
    }
    func tap(_ controller: UIViewController) {
      controller.navigationItem.leftBarButtonItem?.primaryAction?.performWithSender(
        nil, target: nil)
    }

    button(22, on: 20, title: "Edit")
    show([1])
    let first = a.navigationItem.leftBarButtonItem
    button(22, on: 30, title: "Done")
    show([2])
    tap(b)
    check(session.pressed.map(\.0) == [22], "second tab lost its action")
    button(22, on: 20, title: "Edit")
    show([1])
    tap(a)
    check(session.pressed.map(\.0) == [22], "reactivated tab lost its action")
    first?.primaryAction?.performWithSender(nil, target: nil)
    check(session.pressed.count == 1, "reactivation revived a displaced button")

    let retained = a.navigationItem.leftBarButtonItem!
    button(22, on: 30, title: "Done")
    show([3])
    button(22, on: 20, title: "Edit")
    show([1])
    tap(a)
    retained.primaryAction?.performWithSender(nil, target: nil)
    check(session.pressed.map(\.0) == [22], "inactive move revived the old action")

    let beforeSwap = a.navigationItem.leftBarButtonItem!
    show([3], swapped: true)
    show([1])
    tap(a)
    beforeSwap.primaryAction?.performWithSender(nil, target: nil)
    check(session.pressed.map(\.0) == [22], "inactive visit swap revived the old action")

    let removed = a.navigationItem.leftBarButtonItem!
    show([3])
    scene.chromeItems[22] = nil
    session.applyNavigationChrome(changed: false, coverage: [], itemRoutes: [20])
    button(22, on: 20, title: "Edit")
    show([1])
    tap(a)
    removed.primaryAction?.performWithSender(nil, target: nil)
    check(session.pressed.map(\.0) == [22], "inactive removal revived the old action")

    button(32, on: 30, title: "Save")
    show([1, 2])
    show([1, 2], swapped: true)
    tap(a)
    tap(b)
    check(session.pressed.map(\.0) == [32, 22], "swapping routes evicted a live action")
  }

  private static func checkPush(_ session: SessionView, _ snap: Snapshot) {
    let nav = PushNavigation()
    let stack = session.navigation[1]
    let entry = session.entriesByOutlet[1]!.last!
    let bar = snap.chromes[entry.node]?.bar
    defer {
      session.navigation[1] = stack
      if let bar { snap.chromes[entry.node]?.bar = bar }
    }
    func push() -> [String] {
      nav.calls.removeAll()
      session.pushWithChrome(UIViewController(), entry, on: nav)
      return nav.calls
    }
    nav.setNavigationBarHidden(true, animated: false)
    let pushed = ["push Detail true"]
    check(push() == pushed, "sheet push changed its bar")
    session.navigation[1] = nav
    snap.chromes[entry.node]?.bar = 2
    check(push() == pushed, "hidden destination revealed a bar")
    snap.chromes[entry.node]?.bar = 0
    check(push() == pushed + ["hidden false true"], "push missed the animated bar reveal")
    check(push() == pushed, "nested push revealed an already visible bar")
  }

  private static func checkPop(_ session: SessionView, _ snap: Snapshot) {
    let nav = PushNavigation()
    let original = session.navigation[1]
    let entries = session.entriesByOutlet[1]!
    let root = session.controllers[1]!
    let detail = session.controllers[2]!
    let first = snap.chromes[10]
    defer {
      session.navigation[1] = original
      snap.chromes[10] = first
    }
    func pop(_ page: UIViewController, _ source: [ExactSceneEntry]) -> [String] {
      nav.calls.removeAll()
      session.preparePopChrome(nav, page, stack: (1, source))
      return nav.calls
    }
    check(pop(root, entries).isEmpty, "a detached stack took the root bar")
    session.navigation[1] = nav
    check(pop(detail, entries).isEmpty, "showing the current page hid the bar")
    check(pop(root, Array(entries.prefix(1))).isEmpty, "model pop hid the bar twice")
    check(pop(root, entries) == ["hidden true true"], "pop left the Back button over the root")
    check(pop(root, entries).isEmpty, "pop hid an already hidden bar")
    nav.setNavigationBarHidden(false, animated: false)
    nav.calls.removeAll()
    session.preparePopChrome(nav, root, stack: (1, entries), animated: false)
    check(nav.calls == ["hidden true false"], "reduced motion left the Back button over the root")
    snap.chromes[10] = ExactSceneChrome(
      node: 10, bar: 0, mode: 0, title_mode: 0, scroll: 0, header: 0)
    check(pop(root, entries) == ["hidden false true"], "pop missed a visible root bar")
    let nested = entries + [ExactSceneEntry(visit: 3, node: 30, outlet: 1, column: 0)]
    check(pop(detail, nested).isEmpty, "nested pop disturbed a visible bar")
    snap.chromes[10]?.bar = 2
    check(pop(root, entries) == ["hidden true true"], "pop missed an authored hidden bar")
    check(pop(detail, nested) == ["hidden false true"], "pop missed its visible parent")
    check(session.entriesByOutlet[1]?.count == 2, "preparing a pop changed route depth")
  }

  static func checkLeadingTitle(_ session: SessionView, _ snap: Snapshot, _ item: UINavigationItem)
  {
    let key = (UInt64(SceneTable.chrome.rawValue) << 32) | 20
    let original = snap.chromes[20]
    let buttons = item.leftBarButtonItems
    item.backButtonTitle = "Document"
    snap.chromes[20]?.title_mode = 2
    snap.chromes[20]?.title_weight = 500
    snap.chromes[20]?.subtitle = 31
    snap.subtitles[31] = "  In progress "
    session.applyNavigationChrome(changed: true, coverage: [])
    let title = item.leftBarButtonItems?.last
    let stack = title?.customView as? UIStackView
    let labels = stack?.arrangedSubviews.compactMap { $0 as? UILabel } ?? []
    check(labels.count == 2 && labels.first?.text == "Detail", "missing leading heading")
    check(labels.last?.text == "In progress", "missing leading subtitle")
    if #available(iOS 26, *) {
      check(
        item.subtitle == nil && title?.hidesSharedBackground == true,
        "leading heading kept the centered subtitle or shared the button background")
    }
    check(
      item.leftBarButtonItem === buttons?.first && item.titleView != nil, "heading displaced Edit")
    check(item.backButtonTitle == "Document", "heading replaced the document title")
    if #available(iOS 17, *) {
      let original = labels[0].font.pointSize
      session.traitOverrides.preferredContentSizeCategory =
        session.traitCollection.preferredContentSizeCategory == .accessibilityLarge
        ? .large : .accessibilityLarge
      session.updateTraitsIfNeeded()
      session.refreshChromeTitles(nil)
      let expected = item.standardAppearance?.titleTextAttributes[.font] as? UIFont
      check(
        expected?.pointSize != original && labels[0].font == expected,
        "leading title missed a change in text size")
      // UIKit's own title stops growing here.
      let largest = UITraitCollection(preferredContentSizeCategory: .extraExtraLarge)
      let limit = UIFont.preferredFont(forTextStyle: .headline, compatibleWith: largest)
      check(
        labels.allSatisfy { $0.font.pointSize <= limit.pointSize },
        "an accessibility text size made the title longer than the bar")
      session.traitOverrides.remove(UITraitPreferredContentSizeCategory.self)
      session.updateTraitsIfNeeded()
      session.refreshChromeTitles(nil)
    }
    snap.subtitles[31] = "Ready"
    session.refreshChromeTitles([31])
    check(
      labels.last?.text == "Ready" && item.leftBarButtonItems?.last === title,
      "live subtitle replaced the leading item")
    item.backButtonTitle = nil
    snap.store.texts[key] = "Revised"
    snap.chromes[20]?.subtitle = 0
    session.applyNavigationChrome(changed: true, coverage: [])
    check(
      labels.first?.text == "Revised" && labels.last?.isHidden == true,
      "leading heading retained old text")
    check(item.backButtonTitle == nil && item.title == "Revised", "stale Back title")
    snap.chromes[20] = original
    snap.store.texts[key] = "Detail"
    session.applyNavigationChrome(changed: true, coverage: [])
    check(
      item.titleView == nil && item.title == "Detail" && item.leftBarButtonItems == buttons,
      "centered title did not return")
  }

  static func checkTitleSegments(
    _ session: SessionView, _ snap: Snapshot, _ item: UINavigationItem
  ) {
    let (kids, chrome, buttons) = (snap.kids[21], snap.chromes[20], item.leftBarButtonItems)
    let module = UIView()
    item.titleView = module
    func tabs(_ rows: [(id: UInt32, spec: String, flags: UInt32)]) {
      snap.kids[60] = rows.map(\.id)
      for (i, row) in rows.enumerated() {
        snap.chromeItems[row.id] = ExactSceneChromeItem(
          node: row.id, route: 20, header: 21, ordinal: UInt32(i), flags: 1 << 17 | row.flags,
          results: 60)
        snap.store.texts[UInt64(SceneTable.chromeitem.rawValue) << 32 | UInt64(row.id)] = row.spec
      }
      session.applyNavigationChrome(changed: false, coverage: [], itemRoutes: [20])
    }
    let (deck, stats, cards) = ("4:Deck0:0:", "5:Stats0:0:", "5:Cards0:0:")
    let selected: UInt32 = 1 << 9
    snap.kids[21] = (kids ?? []) + [60]
    tabs([(61, deck, selected), (62, stats, 1 << 1), (63, cards, 0)])
    guard let control = item.titleView as? UISegmentedControl else {
      return check(false, "missing title segments")
    }
    check(
      (0..<control.numberOfSegments).map { control.titleForSegment(at: $0) }
        == ["Deck", "Stats", "Cards"], "title segments lost a tab")
    check(
      control.selectedSegmentIndex == 0 && !control.isEnabledForSegment(at: 1)
        && control.isEnabledForSegment(at: 2), "title segments lost their state")
    check(item.title == "Detail", "title segments took the title from Back")
    check(control.accessibilityLabel == "Detail", "title segments lost their name")
    check(item.leftBarButtonItems == buttons, "a tab became a bar button")
    session.pressed.removeAll()
    func choose(_ index: Int) {
      control.selectedSegmentIndex = index
      // Without an application the control sends nothing itself.
      for action in control.actions(forTarget: control, forControlEvent: .valueChanged) ?? [] {
        _ = control.perform(NSSelectorFromString(action))
      }
    }
    choose(2)
    check(
      session.pressed.map(\.0) == [63] && control.selectedSegmentIndex == 0,
      "a segment moved before the app chose it")
    snap.labelled = [60]
    tabs([(61, deck, 0), (62, stats, 0), (63, cards, selected)])
    check(
      item.titleView === control && control.selectedSegmentIndex == 2
        && control.isEnabledForSegment(at: 1), "title segments missed the published choice")
    check(control.accessibilityLabel == "Views", "title segments lost the list's name")
    snap.blockedTargets = [61]
    choose(0)
    check(session.pressed.count == 1, "a blocked segment dispatched a press")
    snap.blockedTargets = []
    for (spec, title, name) in [
      ("0:4:star9:Favourite", nil, "Favourite"), ("5:Stats0:0:", "Stats", nil),
    ] as [(String, String?, String?)] {
      tabs([(61, deck, 0), (62, spec, 0), (63, cards, selected)])
      check(
        control.titleForSegment(at: 1) == title
          && control.imageForSegment(at: 1)?.accessibilityLabel == name,
        "a segment kept its old icon or text")
    }
    if #available(iOS 27.1, *), let owner = session.controllers[2] {
      // Arranged panes choose the title's size. The tabs have no other place.
      let panes = ArrangementBar()
      session.arrangementOwner = owner
      panes.apply(
        ArrangementSettings(layout: "horizontal", title: "large"), to: owner, primary: nil,
        secondary: nil)
      session.applyNavigationChrome(changed: true, coverage: [])
      check(
        item.titleView === control && item.largeTitleDisplayMode == .always,
        "arranged panes hid the title segments")
      panes.release(owner)
      session.arrangementOwner = nil
      session.applyNavigationChrome(changed: true, coverage: [])
    }
    // A leading title takes the same view in turn.
    snap.kids[21] = kids
    snap.chromes[20]?.title_mode = 2
    session.applyNavigationChrome(changed: true, coverage: [])
    check(item.titleView != nil && item.titleView !== control, "missing leading heading")
    snap.chromes[20] = chrome
    snap.kids[21] = (kids ?? []) + [60]
    session.applyNavigationChrome(changed: true, coverage: [])
    let returned = item.titleView as? UISegmentedControl
    check(returned?.selectedSegmentIndex == 2, "title segments did not return")
    snap.kids[21] = kids
    session.applyNavigationChrome(changed: true, coverage: [])
    check(item.titleView === module, "title segments kept a module's title view")
    snap.labelled.insert(65)
    snap.kids[64] = [65, 66]
    snap.kids[21] = (kids ?? []) + [64, 60]
    session.applyNavigationChrome(changed: true, coverage: [])
    check(item.titleView is UISegmentedControl, "wordmark displaced segments")
    snap.kids[21] = (kids ?? []) + [64]
    for id: UInt32 in 64...66 {
      snap.hidden = id
      session.applyNavigationChrome(changed: true, coverage: [])
      check(item.titleView === module, "hidden node \(id) installed a wordmark")
    }
    snap.hidden = nil
    if #available(iOS 17, *) {
      session.traitOverrides.displayScale = 3
      session.updateTraitsIfNeeded()
    }
    session.applyNavigationChrome(changed: true, coverage: [])
    guard let mark = item.titleView as? UIImageView else {
      return check(false, "missing inline wordmark")
    }
    if #available(iOS 17, *) {
      check(session.imageLoader.pixels.width >= 288, "4:1 wordmark undersampled at 3x")
      session.traitOverrides.remove(UITraitDisplayScale.self)
      session.updateTraitsIfNeeded()
    }
    let image = UIGraphicsImageRenderer(size: CGSize(width: 160, height: 40)).image { _ in }
    session.imageLoader.pending.removeFirst()(.success(LoadedImage(image: image)))
    check(
      mark.bounds.size == CGSize(width: 96, height: 24)
        && mark.contentMode == .scaleAspectFit && mark.image?.renderingMode == .alwaysTemplate
        && mark.tintColor == .label, "wordmark lost size, fit or label tint")
    check(
      item.title == "Detail" && mark.isAccessibilityElement && mark.accessibilityLabel == item.title
        && mark.accessibilityTraits == .header, "wordmark lost the heading")
    let page = session.controllers[2]!
    session.arrangementOwner = page
    syncArrangementTitle(session, page, 20)
    check(item.titleView === module, "wordmark displaced the arrangement")
    session.arrangementOwner = nil
    syncArrangementTitle(session, page, 20)
    check(item.titleView is UIImageView, "wordmark did not return after the arrangement")
    session.imageLoader.pending.removeFirst()(.failure(URLError(.cannotDecodeContentData)))
    check(item.titleView === module, "failed wordmark kept the title view")
    session.applyNavigationChrome(changed: true, coverage: [])
    session.imageLoader.pending.removeFirst()(.success(LoadedImage(image: image)))
    session.entryByNode[20] = snap.entries[1]
    func changeSource(_ source: String) {
      session.markSource = source
      session.applyNavigationChrome(
        changed: false, coverage: [], touched: [65], ancestors: [64, 21, 20])
    }
    changeSource("assets/new.png")
    check(session.imageLoader.source == "assets/new.png", "wordmark ignored a new source")
    changeSource("")
    check(item.titleView === module, "empty source kept the wordmark")
    session.entryByNode[20] = nil
    session.markSource = "assets/mark.png"
    snap.kids[21] = kids
    session.applyNavigationChrome(changed: true, coverage: [])
    session.imageLoader.pending.removeFirst()(.success(LoadedImage(image: image)))
    check(item.titleView === module, "wordmark kept a module's title view")
    snap.labelled.remove(65)
    snap.kids[64] = nil
    item.titleView = nil
    for id: UInt32 in 60...63 { (snap.chromeItems[id], snap.kids[id]) = (nil, nil) }
    session.pressed.removeAll()
  }

  static func checkRename(_ session: SessionView, _ snap: Snapshot, _ item: UINavigationItem) {
    let kids = snap.kids[21]
    snap.kids[21] = (kids ?? []) + [67]
    snap.subtitles[67] = "Detail"
    func project(_ flags: UInt32) {
      snap.chromeItems[67] = ExactSceneChromeItem(
        node: 67, route: 20, header: 21, ordinal: 0, flags: flags)
      session.applyNavigationChrome(changed: true, coverage: [])
    }
    let title: UInt32 = 1 << 25
    snap.kinds[67] = .button
    project(1 << 18)
    check(item.renameDelegate == nil, "horizontal button offered Rename")
    project(title)
    check(item.renameDelegate == nil, "non-field offered Rename")
    snap.kinds[67] = .field
    project(title | 2)
    check(item.renameDelegate == nil, "disabled field offered Rename")
    session.arrangementOwner = session.controllers[2]
    project(title)
    check(item.renameDelegate == nil, "arranged pane offered Rename")
    session.arrangementOwner = nil
    project(title)
    guard let editor = item.renameDelegate, item.titleMenuProvider != nil else {
      return check(false, "missing Rename menu")
    }
    func begin() {
      let (text, range) = editor.navigationItem(
        item, willBeginRenamingWith: "", selectedRange: "".startIndex..<"".endIndex)
      check(text[range] == "Detail", "Rename did not select the controlled title")
    }
    func finish(_ value: String) {
      item.title = value
      editor.navigationItem(item, didEndRenamingWith: value)
      check(item.title == "Detail", "Rename exposed an unsaved title")
    }
    begin()
    finish("Detail")
    begin()
    finish("   ")
    begin()
    snap.blockedTargets.insert(67)
    finish("Blocked")
    snap.blockedTargets.remove(67)
    check(session.renamed.isEmpty, "cancelled, invalid or blocked title sent a write")
    begin()
    finish("Summit")
    editor.navigationItem(item, didEndRenamingWith: "Again")
    check(
      session.renamed.count == 1 && session.renamed.first?.0 == 67
        && session.renamed.first?.1 == "Summit", "Rename did not send one changed string")
    begin()
    snap.generations[67] = 8
    finish("Retired")
    snap.generations[67] = nil
    begin()
    snap.kids[21] = kids
    snap.chromeItems[67] = nil
    snap.kinds[67] = nil
    snap.subtitles[67] = nil
    session.applyNavigationChrome(changed: true, coverage: [])
    finish("Removed")
    check(
      item.renameDelegate == nil && item.titleMenuProvider == nil && session.renamed.count == 1,
      "a retired title kept Rename")
  }

  static func checkTitles(_ session: SessionView, _ bar: UINavigationBar, _ item: UINavigationItem)
  {
    guard let snap = session.snapshot else { fatalError() }
    checkPush(session, snap)
    checkPop(session, snap)
    let original = bar.standardAppearance.titleTextAttributes[.font] as? UIFont
    let edge = UINavigationBarAppearance()
    edge.backgroundEffect = UIBlurEffect(style: .systemMaterial)
    edge.shadowColor = .systemOrange
    bar.scrollEdgeAppearance = edge
    let medium = UIFont.systemFont(
      ofSize: UIFont.preferredFont(forTextStyle: .headline, compatibleWith: bar.traitCollection)
        .pointSize,
      weight: .medium)
    session.projectedSubtitles.removeAll()
    snap.subtitles[31] = "  Current\nrun "
    snap.chromes[20]?.title_weight = 500
    snap.chromes[20]?.subtitle = 31
    session.applyNavigationChrome(changed: true, coverage: [])
    if #available(iOS 26, *) {
      print("CHROME_NATIVE_SUBTITLE")
      check(item.subtitle == "Current run", "missing native subtitle")
      snap.subtitles[31] = "Build\u{a0}7"
      session.refreshChromeTitles([32])
      check(item.subtitle == "Current run", "unrelated text changed subtitle")
      let button = UInt64(SceneTable.chromeitem.rawValue) << 32 | 22
      let originalButton = snap.store.texts[button]
      snap.store.texts[button] = "4:Done0:4:Done"
      session.applyNavigationChrome(changed: false, coverage: [], itemRoutes: [20], touched: [31])
      check(item.subtitle == "Build\u{a0}7", "subtitle update lost nonbreaking space")
      check(
        session.projectedSubtitles == ["Current run", "Build\u{a0}7"],
        "module missed a projected title or received unrelated text")
      check(session.projectedButton == "Done", "module saw a stale button")
      snap.store.texts[button] = originalButton
      session.applyNavigationChrome(changed: false, coverage: [], itemRoutes: [20])
      check(session.projectedSubtitles.count == 2, "button change projected a title")
      session.projectedSubtitles.removeAll()
      item.standardAppearance?.shadowColor = .cyan
      session.refreshChromeTitles(nil)

      check(
        session.projectedSubtitles == [item.subtitle], "module missed a title appearance change")
    }
    for a in [
      item.standardAppearance, item.compactAppearance, item.scrollEdgeAppearance,
      item.compactScrollEdgeAppearance,
    ] {
      check(a?.titleTextAttributes[.font] as? UIFont == medium, "inline heading lost its weight")
    }
    if #available(iOS 26, *) {
      check(
        item.standardAppearance?.shadowColor == .magenta,
        "appearance refresh erased module decoration")
    }
    checkRouteChanges(session, snap, item)
    check(
      item.scrollEdgeAppearance?.backgroundEffect != nil, "styled title lost the bar's material")
    check(
      bar.standardAppearance.titleTextAttributes[.font] as? UIFont == original,
      "one route styled the whole bar")
    // The destination has no parent when UIKit first reads the item.
    let pending = UIViewController()
    let pendingChrome = session.projectChromeTitle(pending, 20, in: snap, on: bar)
    let pendingItem = pending.navigationItem
    check(pending.title == "Detail", "push began without its heading")
    check(
      pendingItem.scrollEdgeAppearance?.backgroundEffect != nil
        && pendingItem.scrollEdgeAppearance?.shadowColor == edge.shadowColor,
      "unattached item lost the destination bar's material")
    check(
      pendingItem.standardAppearance?.titleTextAttributes[.font] as? UIFont == medium,
      "push began without its heading weight")
    if #available(iOS 26, *) {
      check(pendingItem.subtitle == "Build\u{a0}7", "push began without its subtitle")
    }
    let prePush = UIViewController()
    let prePushSnap = Snapshot()
    prePushSnap.kids[91] = [92]
    prePushSnap.chromes[90] = ExactSceneChrome(
      node: 90, bar: 1, mode: 1, title_mode: 0, scroll: 0, header: 91)
    prePushSnap.chromeItems[92] = ExactSceneChromeItem(
      node: 92, route: 90, header: 91, ordinal: 0, flags: 1)
    prePushSnap.store.texts[(UInt64(SceneTable.chromeitem.rawValue) << 32) | 92] = "4:Save0:0:"
    let prePushSession = SessionView(frame: .zero)
    prePushSession.snapshot = prePushSnap
    let preBar = prePushSession.projectChromeTitle(prePush, 90, in: prePushSnap, on: bar)
    prePushSession.applyChromeBarItems(prePush, routeNode: 90, chrome: preBar, in: prePushSnap)
    check(
      prePush.navigationItem.rightBarButtonItems?.first?.title == "Save",
      "push began without its bar items")
    _ = pendingChrome
    let previous = item.standardAppearance
    session.applyNavigationChrome(changed: true, coverage: [])
    check(item.standardAppearance === previous, "an unchanged title rewrote its appearance")
    snap.chromes[20]?.mode = 2
    snap.chromes[20]?.title_mode = 1
    snap.chromes[20]?.title_weight = 700
    session.applyNavigationChrome(changed: true, coverage: [])
    let key = (UInt64(SceneTable.chrome.rawValue) << 32) | 20
    for blank in ["", "\u{00A0}", "   ", "\u{200B}"] {
      snap.store.texts[key] = blank
      session.applyNavigationChrome(changed: true, coverage: [])
      check(
        session.controllers[2]?.title == "",
        "a blank title must stay empty for accessibility")
      if #available(iOS 26, *) {
        check(
          item.largeTitle == (blank.isEmpty ? nil : blank),
          "reserve the blank large title line")
      }
    }
    // Transition directly from a non-empty blank large title to inline mode.
    snap.chromes[20]?.title_mode = 0
    session.applyNavigationChrome(changed: true, coverage: [])
    if #available(iOS 26, *) {
      check(item.largeTitle == nil, "clearing large title must drop blank largeTitle")
    }
    // Restore a non-empty blank large title, then transition directly to a visible large title.
    snap.chromes[20]?.title_mode = 1
    snap.store.texts[key] = "\u{00A0}"
    session.applyNavigationChrome(changed: true, coverage: [])
    if #available(iOS 26, *) {
      check(
        item.largeTitle == "\u{00A0}", "restoring blank large title must keep nonbreaking space")
    }
    snap.store.texts[key] = "Detail"
    session.applyNavigationChrome(changed: true, coverage: [])
    check(session.controllers[2]?.title == "Detail", "restore native title fallback")
    if #available(iOS 26, *) {
      check(item.largeTitle == nil, "restore native title fallback")
    }
    if #available(iOS 27.1, *) {
      guard let owner = session.controllers[2] else {
        check(false, "missing route owner for arrangement blank title check")
        return
      }
      let arr = ArrangementBar()
      let largeSettings = try! JSONDecoder().decode(
        ArrangementSettings.self,
        from: Data("{\"pane-layout\":\"horizontal\",\"title-display\":\"large\"}".utf8))
      let inlineSettings = try! JSONDecoder().decode(
        ArrangementSettings.self,
        from: Data("{\"pane-layout\":\"horizontal\",\"title-display\":\"inline\"}".utf8))
      snap.chromes[20]?.title_mode = 0
      snap.store.texts[key] = "\u{00A0}"
      session.applyNavigationChrome(changed: true, coverage: [])
      check(
        owner.title == "" && item.largeTitle == nil, "inline blank must start with nil largeTitle")
      arr.apply(largeSettings, to: owner, primary: nil, secondary: nil)
      syncArrangementTitle(session, owner, 20)
      check(
        owner.title == "" && item.largeTitle == "\u{00A0}",
        "arrangement large mode must reserve blank largeTitle")
      arr.apply(inlineSettings, to: owner, primary: nil, secondary: nil)
      syncArrangementTitle(session, owner, 20)
      check(
        owner.title == "" && item.largeTitle == nil,
        "arrangement inline mode must clear blank largeTitle")
      arr.apply(largeSettings, to: owner, primary: nil, secondary: nil)
      syncArrangementTitle(session, owner, 20)
      check(
        owner.title == "" && item.largeTitle == "\u{00A0}",
        "arrangement large mode restore must reserve blank largeTitle")
      arr.release(owner)
      syncArrangementTitle(session, owner, 20)
      check(
        owner.title == "" && item.largeTitle == nil,
        "arrangement release must restore nil largeTitle")
      snap.store.texts[key] = "Detail"
      snap.chromes[20]?.title_mode = 2
      session.applyNavigationChrome(changed: true, coverage: [])
      check(item.titleView != nil, "missing leading heading")
      let leading = item.leftBarButtonItems?.last
      session.projectedSubtitles.removeAll()
      session.arrangementOwner = owner
      arr.apply(largeSettings, to: owner, primary: nil, secondary: nil)
      syncArrangementTitle(session, owner, 20)
      check(
        item.titleView == nil && item.leftBarButtonItems?.last !== leading,
        "arrangement kept a second heading beside its large title")
      check(
        session.projectedSubtitles == [item.subtitle] && item.subtitle != nil,
        "module missed the arranged subtitle")
      arr.apply(inlineSettings, to: owner, primary: nil, secondary: nil)
      session.applyNavigationChrome(changed: true, coverage: [])
      check(item.titleView == nil, "a header update displaced the arranged title")
      arr.release(owner)
      session.projectedSubtitles.removeAll()
      session.arrangementOwner = nil
      syncArrangementTitle(session, owner, 20)
      check(item.titleView != nil, "releasing the arrangement lost the leading title")
      check(session.projectedSubtitles == [nil], "module missed the restored leading title")
    } else {
      print("CHROME_ARRANGEMENT_REQUIRES_IOS_27_1")
    }
    let large = UIFont.systemFont(
      ofSize: UIFont.preferredFont(forTextStyle: .largeTitle, compatibleWith: bar.traitCollection)
        .pointSize,
      weight: .bold)
    check(
      item.scrollEdgeAppearance?.largeTitleTextAttributes[.font] as? UIFont == large,
      "transparent edge lost large title weight")
    check(
      item.scrollEdgeAppearance?.backgroundEffect == nil, "styled edge stopped being transparent")
    snap.chromes[20]?.mode = 0
    snap.chromes[20]?.title_mode = 0
    snap.chromes[20]?.title_weight = 0
    snap.chromes[20]?.subtitle = 0
    session.applyNavigationChrome(changed: true, coverage: [])
    if #available(iOS 26, *) {
      check(item.subtitle == nil, "old subtitle survived removal")
      check(session.projectedSubtitles.last == .some(nil), "module missed subtitle removal")
    }
    check(
      item.standardAppearance == nil && item.compactAppearance == nil
        && item.scrollEdgeAppearance == nil && item.compactScrollEdgeAppearance == nil,
      "clearing heading weight kept a styled appearance")
    checkBackground(session, snap, item)
    checkGround(session, snap, item)
    checkSchemes(session, snap, item)
    checkStatusBar(session)
    checkButtonOwners()
    checkLeadingTitle(session, snap, item)
    checkRename(session, snap, item)
    checkTitleSegments(session, snap, item)
  }
}
