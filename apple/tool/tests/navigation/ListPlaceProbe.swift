/// Takes touches past its edge unless it clips, as a scene box does. Counts the views put into it.
private final class PlacedView: UIView {
  override func point(inside point: CGPoint, with event: UIEvent?) -> Bool {
    !clipsToBounds && layer.mask == nil || super.point(inside: point, with: event)
  }
  var moves = 0
  override func insertSubview(_ view: UIView, aboveSubview sibling: UIView) {
    moves += 1
    super.insertSubview(view, aboveSubview: sibling)
  }
  override func insertSubview(_ view: UIView, at index: Int) {
    moves += 1
    super.insertSubview(view, at: index)
  }
}

@main
@MainActor
struct ListPlaceProbe {
  static func main() {
    var failures: [String] = []
    func check(_ ok: Bool, _ message: String) { if !ok { failures.append(message) } }

    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 402, height: 874))
    let owner = UIViewController()
    window.rootViewController = owner
    window.isHidden = false
    let session = SessionView(frame: CGRect(x: 0, y: 62, width: 402, height: 778))
    owner.view.addSubview(session)
    session.owner = owner
    let nav = UINavigationController(rootViewController: UIViewController())
    session.navigation[1] = nav

    // The pages are in a column (10) without a view. A tab list (2) and a drawer (6) follow it.
    let snap = Snapshot()
    session.snapshot = snap
    snap.parents = [1: -1, 5: 1, 10: 1, 11: 10, 2: 1, 3: 2, 4: 2, 6: 1, 7: 1]
    snap.kids = [1: [5, 10, 2, 7, 6], 10: [11], 2: [3, 4]]
    snap.all = [1, 5, 10, 11, 2, 3, 4, 7, 6]
    snap.sideTexts.texts = [3: "4:Home10:house.fill0:", 4: "8:Settings4:gear0:"]
    snap.tabBarRow = ExactSceneTabBar(
      node: 2, outlet: 1, selected_index: 0, hidden: 0, accessory: 0)
    for (index, node) in [UInt32(3), 4].enumerated() {
      snap.itemRows[node] = ExactSceneTabBarItem(
        node: node, bar: 2, ordinal: UInt32(index), flags: index == 0 ? 1 : 0)
    }
    session.mountedRoots = [1]
    session.pages = [11]
    session.groups = [1: [ExactSceneEntry(node: 11, outlet: 1)]]

    let root = PlacedView(frame: session.bounds)
    let (earlier, drawer) = (UIButton(), UIButton())
    earlier.frame = CGRect(x: 0, y: 350, width: 280, height: 150)
    drawer.frame = earlier.frame
    // A box that only paints is a layer.
    let (strip, shade) = (CALayer(), CALayer())
    session.addSubview(root)
    [earlier, drawer].forEach(root.addSubview)
    [strip, shade].forEach { root.layer.insertSublayer($0, below: drawer.layer) }
    session.views = [1: root, 5: earlier, 6: drawer]
    session.layers = [2: strip, 7: shade]
    session.placements = [2: root]

    func hit(_ y: CGFloat) -> UIView? {
      window.hitTest(session.convert(CGPoint(x: 155, y: y), to: window), with: nil)
    }
    func tabs() -> UITabBarController? {
      owner.children.compactMap { $0 as? UITabBarController }.first
    }
    func sync(_ step: String, bottom: CGFloat = 778, offset: CGFloat = 0) {
      session.syncTabBarHost()
      guard let tabs = tabs() else { return check(false, "\(step): no tab controller") }
      tabs.view.layoutIfNeeded()
      check(tabs.view.superview === root, "\(step): the tabs are in another view")
      check(
        tabs.view.convert(tabs.view.bounds, to: session)
          == CGRect(x: 0, y: -offset, width: 402, height: bottom),
        "\(step): the tabs fill \(tabs.view.frame)")
      if bottom - offset < 725 {
        check(hit(725)?.isDescendant(of: tabs.view) != true, "\(step): hit outside the clip")
      }
      check(
        hit(bottom - offset - 53)?.isDescendant(of: tabs.tabBar) == true,
        "\(step): the bar is covered")
    }
    func order() -> [String] {
      let names = [
        earlier.layer: "earlier", strip: "strip", shade: "shade", drawer.layer: "drawer",
        tabs()?.view.layer ?? CALayer(): "tabs",
      ]
      return (root.layer.sublayers ?? []).compactMap { names[$0] }
    }

    sync("start")
    check(order() == ["earlier", "strip", "tabs", "shade", "drawer"], "start: \(order())")
    check(hit(400) === drawer, "the drawer is covered")
    let moves = root.moves
    sync("again")
    check(root.moves == moves, "an unchanged scene moved the tabs")

    // The scene puts a new view above the last one that it mounted, which is before the tabs.
    drawer.removeFromSuperview()
    sync("closed")
    check(hit(400) !== earlier, "a control before the tabs covers the page")
    root.insertSubview(drawer, aboveSubview: earlier)
    root.layer.insertSublayer(drawer.layer, above: strip)
    sync("opened")
    check(hit(400) === drawer, "an opened drawer is covered")

    session.ranks[2] = 4
    sync("ranked")
    check(tabs()?.view.layer.zPosition == 4, "the tabs do not have the rank of their list")
    session.ranks = [:]

    // A higher rank covers the tabs from any place, also from one before the list.
    root.bringSubviewToFront(earlier)
    session.layers[2] = nil
    earlier.layer.zPosition = 1
    sync("raised")
    check(order() == ["tabs", "strip", "drawer", "shade", "earlier"], "raised: \(order())")
    earlier.layer.zPosition = 0
    root.sendSubviewToBack(earlier)
    session.layers[2] = strip

    // A faded box around the list alone holds no pages.
    let box = PlacedView(frame: CGRect(x: 0, y: 645, width: 402, height: 50))
    box.alpha = 0.5
    root.insertSubview(box, belowSubview: drawer)
    (snap.parents[2], snap.parents[20]) = (20, 1)
    (snap.kids[1], snap.kids[20]) = ([10, 20, 7, 6], [2])
    session.views[20] = box
    (session.placements[2], session.placements[20]) = (box, root)
    sync("boxed")
    check(hit(400) === drawer, "a drawer is covered beside a box around the list")

    box.isUserInteractionEnabled = false
    func fit(_ left: CGFloat, _ right: CGFloat) {
      box.frame = CGRect(x: left, y: 645, width: root.bounds.width - left - right, height: 0)
      session.frames[20] = box.frame
      sync("inset")
      guard let bar = tabs()?.tabBar else { return }
      let area = bar.convert(bar.bounds, to: root)
      check(
        area.minX == left && area.maxX == box.frame.maxX,
        "bar spans \(area.minX)...\(area.maxX), expected \(left)...\(box.frame.maxX)")
    }
    fit(0, 80)
    fit(40, 0)
    fit(0, 0)

    // A window without a scene gets a bottom bar even on a Duo. Give its tabs a
    // full-size hit target beside the bar, as UIKit does for the vertical capsule.
    if #available(iOS 27, *) {
      guard let tabs = tabs(), let barParent = tabs.tabBar.superview else {
        fputs("FAIL: no bar for the column\n", stderr)
        exit(2)
      }
      let bar = tabs.tabBar
      let original = bar.frame
      let other = UIView(frame: tabs.view.convert(tabs.view.bounds, to: barParent))
      let column = UIView(frame: other.bounds)
      other.addSubview(column)
      bar.frame = CGRect(x: 333, y: 0, width: 69, height: tabs.view.bounds.height)
      bar.layoutIfNeeded()
      // UIKit's first layout has the column, and no tab in it that a touch reaches.
      other.isUserInteractionEnabled = false
      func afterRetry(_ verify: @escaping @MainActor () -> Void) {
        var done = false
        DispatchQueue.main.async {
          verify()
          done = true
        }
        let limit = Date().addingTimeInterval(5)
        while !done && Date() < limit {
          RunLoop.main.run(mode: .default, before: limit)
        }
        check(done, "the main queue did not drain")
      }

      tabs.view.addSubview(other)
      session.frames[20] = CGRect(x: 0, y: root.bounds.height - 85, width: 402, height: 0)
      session.layoutTabBarHost()
      tabs.view.layoutIfNeeded()
      afterRetry {
        check(column.frame == other.bounds, "the bar resized a view beside the page")
      }
      barParent.addSubview(other)
      let second = UIView(frame: other.bounds)
      other.addSubview(second)
      session.frames[20] = CGRect(x: 0, y: root.bounds.height - 80, width: 402, height: 0)
      session.layoutTabBarHost()
      tabs.view.layoutIfNeeded()
      afterRetry {
        check(
          column.frame == other.bounds && second.frame == other.bounds,
          "the bar resized one of two possible columns")
      }
      second.removeFromSuperview()
      for gap: CGFloat in [70, 0] {
        session.frames[20] = CGRect(x: 0, y: root.bounds.height - gap, width: 402, height: 0)
        session.layoutTabBarHost()
        tabs.view.layoutIfNeeded()
        check(
          column.frame.height == root.bounds.height - gap,
          "the first layout leaves an empty column under the list")
      }
      other.removeFromSuperview()
      other.isUserInteractionEnabled = true
      // Queue the buttons just before the retry. Read the result just after it, before a
      // later UIKit layout can place the column on its own.
      DispatchQueue.main.async {
        barParent.addSubview(other)
        if let last = tabs.tabs.last?.frame(in: other) {
          // Only the first tab can lead to the column.
          let cover = UIView(frame: CGRect(x: 0, y: 0, width: 2, height: 2))
          cover.center = CGPoint(x: last.midX, y: last.midY)
          other.addSubview(cover)
        }
      }
      for gap: CGFloat in [60, 90, 0] {
        session.frames[20] = CGRect(x: 0, y: root.bounds.height - gap, width: 402, height: 0)
        session.layoutTabBarHost()
        tabs.view.layoutIfNeeded()
        var height: CGFloat?
        if other.superview == nil {
          afterRetry { height = column.frame.height }
        }
        check(
          (height ?? column.frame.height) == root.bounds.height - gap,
          "the column ignores the list bottom")
      }
      check(tabs.view.bounds == root.bounds, "the column shortened the page")
      other.removeFromSuperview()
      bar.frame = original
    } else {
      print("COLUMN_UNAVAILABLE")
    }

    // A painted route column gives the pages their own place below a control before the list.
    let pages = UIView(frame: root.bounds)
    root.insertSubview(pages, belowSubview: earlier)
    session.views[10] = pages
    snap.kids[1] = [10, 5, 20, 7, 6]
    sync("route")
    check(hit(400) === drawer, "the drawer is covered beside a painted route")
    drawer.removeFromSuperview()
    check(hit(400) === earlier, "the pages cover a control between the route and the list")

    root.frame.size.height = 695
    root.clipsToBounds = true
    sync("clipped route", bottom: 695)
    check(hit(400) === earlier, "the clipped route covers the control")
    root.clipsToBounds = false
    root.frame = session.bounds
    sync("unclipped route")
    let scroller = UIScrollView(frame: session.bounds)
    session.addSubview(scroller)
    scroller.addSubview(root)
    scroller.contentOffset.y = 55
    sync("scrolling route", offset: 55)
    session.addSubview(root)
    scroller.removeFromSuperview()
    sync("restored route")
    check(hit(400) === earlier, "restoring the route covered a control")

    session.groups = [:]
    session.navigation = [:]
    snap.tabBarRow?.hidden = 1
    session.syncTabBarHost()
    check(hit(400) === earlier, "the empty hidden tabs cover sign-in")
    check(session.tabBarAccessibleViews().isEmpty, "hidden tabs still publish accessible views")
    session.groups = [1: [ExactSceneEntry(node: 11, outlet: 1)]]
    session.navigation[1] = nav
    session.syncTabBarHost()
    check(tabs()?.view.isHidden == false, "the returning page is hidden with the bar")
    snap.tabBarRow?.hidden = 0
    snap.kids[1] = [10, 20, 7, 6]
    session.views[10] = nil
    pages.removeFromSuperview()
    root.addSubview(drawer)
    (session.views[20], session.placements[2]) = (nil, root)
    box.removeFromSuperview()

    // Nothing before the list has a layer.
    session.layers = [7: shade]
    sync("first")
    let first = root.moves
    sync("first again")
    check(root.moves == first, "an unchanged scene moved the first tabs")

    // A parent that ends above the bar holds the tabs whole unless it clips or scrolls them.
    root.frame.size.height = 695
    sync("short")
    root.clipsToBounds = true
    sync("clipped", bottom: 695)
    check(hit(400) === drawer, "the clipped drawer is covered")
    root.clipsToBounds = false
    let mask = CAShapeLayer()
    mask.path = CGPath(rect: root.bounds, transform: nil)
    root.frame = session.bounds
    root.layer.mask = mask
    sync("masked", bottom: 695)
    check(hit(400) === drawer, "the masked drawer is covered")
    root.layer.mask = nil
    root.frame.size.height = 695
    sync("whole again")
    let scroll = UIScrollView(frame: session.bounds)
    session.addSubview(scroll)
    scroll.addSubview(root)
    scroll.contentOffset.y = 85
    sync("scrolled", offset: 85)
    check(hit(315) === drawer, "the drawer in the scroller is covered")

    // SceneScroll moves its mask with the viewport. Its children stay in content coordinates.
    root.frame.origin = CGPoint(x: 20, y: 45)
    root.clipsToBounds = true
    scroll.layer.mask = mask
    for offset in [CGPoint.zero, CGPoint(x: 12, y: 85)] {
      scroll.contentOffset = offset
      mask.frame = scroll.bounds
      session.syncTabBarHost()
      check(
        tabs()?.view.frame == CGRect(x: 0, y: 0, width: 382, height: 650),
        "the scroll mask moved the tabs at \(offset)")
    }

    if failures.isEmpty {
      print("LIST_PLACE_PASSED")
      exit(0)
    }
    for failure in failures { fputs("FAIL: \(failure)\n", stderr) }
    exit(2)
  }
}
