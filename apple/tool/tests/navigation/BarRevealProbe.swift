import UIKit

func usesScrollPadding(_: SessionView) -> Bool { false }
func usesScrollTerms(_: SessionView) -> Bool { false }
func usesSnap(_: SessionView) -> Bool { false }
func snapPagesFill(_: SessionView, _: UInt32) -> Bool { false }
func scrollPolicyHook(_: SessionView, _: UInt32) -> ViewportScrollInsets.Policy? { nil }
func isScrollLabel(_: UIView.Type) -> Bool { false }
class ViewportScroll: UIScrollView {
  var stripInsets = UIEdgeInsets.zero
  var stripReader: (end: Bool, expected: CGFloat)?
  func clearBar() {}
}
struct SnapRests {
  init(_: SessionView, _: Snapshot, _: Revision) {}
  func restore(_: SessionView, _: Snapshot) {}
}
struct ReadingPosition {
  static func saved(_: UIScrollView) -> Self? { nil }
  func restore(in _: SessionView) {}
}
extension SessionView {
  func scrollPort(_ view: UIView?) -> UIScrollView? { view as? UIScrollView }
  func readingPosition(_: UInt32, resizing: Bool) -> ReadingPosition? { nil }
  func readingPosition(_: ExactSceneNode) -> ReadingPosition? { nil }
  func scrollAncestor(_: UInt32) -> UInt32? { nil }
  func applyViewportFit(cover: Bool, revision: Revision) {}
  func preGrowScrollExtents(
    _: [ExactSceneNode], frameSet: Set<UInt32>, scrolls: inout Set<UInt32>,
    resize: (UIScrollView, UInt32, CGSize) -> Void
  ) {}
  func syncScrollExtents(
    _: inout Set<UInt32>, removals: [ExactSceneRemoval], snapshot: Snapshot,
    resize: (UIScrollView, UInt32, CGSize) -> Void
  ) {}
  func recordScrollFrame(
    _ id: UInt32, _ scroll: UIScrollView, _ positions: inout [UInt32: ViewportScrollInsets.Position]
  ) {}
  func retireScrollInset(_ id: UInt32, _ scroll: UIView?, keepingDisplay: Bool) {}
  func applyReportedInsets(_: [UInt32: ViewportScrollInsets.Position], policies: Set<UInt32> = []) {
  }
  struct Owner { var route: UInt32? }
  func reconcileScrollRoute(_: UInt32, _: UIScrollView, _ route: UInt32?) -> Owner {
    Owner(route: route)
  }
}

@MainActor func syncArrangements(
  _ host: SessionView, _: Revision, moved: Bool, routeBars: () -> Void
) -> Bool {
  routeBars()
  return host.bindPane?() ?? false
}

private final class RevealNavigation: UINavigationController {
  var reveal: (() -> Void)?
  override func setNavigationBarHidden(_ hidden: Bool, animated: Bool) {
    super.setNavigationBarHidden(hidden, animated: false)
    if !hidden { reveal?() }
  }
}

@MainActor func checkFirstBar(_ check: (Bool, String) -> Void) {
  final class Reader: UIScrollView {
    var zoom = false
    override var isZooming: Bool { zoom }
    var clearance: CGFloat = 0
    override var adjustedContentInset: UIEdgeInsets {
      UIEdgeInsets(top: clearance, left: 0, bottom: 0, right: 0)
    }
  }
  final class Refresh: UIRefreshControl {
    override var isRefreshing: Bool { true }
  }
  for (name, start, expected) in [
    ("rest", 0, -80), ("scrolled", 600, 520), ("refresh", -120, -120), ("zoom", 600, 300),
  ] {
    let host = SessionView()
    let scene = Snapshot()
    host.snapshot = scene
    scene.entries = [.init(visit: 1, node: 20, outlet: 1)]
    let page = UIViewController()
    let nav = RevealNavigation(rootViewController: page)
    nav.setNavigationBarHidden(true, animated: false)
    host.controllers[1] = page
    host.navigation[1] = nav
    let list = Reader(frame: CGRect(x: 0, y: 0, width: 320, height: 400))
    list.contentSize.height = 1800
    list.contentInsetAdjustmentBehavior = .never
    if name == "refresh" { list.refreshControl = Refresh() }
    list.zoom = name == "zoom"
    list.contentOffset.y = CGFloat(start)
    host.views[11] = list
    host.scrollInsets.cover = true
    host.scrollInsets.routes[11] = 20
    host.scrollInsets.scrolls[20] = [11]
    // Model the clearance and clamp UIKit can supply during the bar change.
    nav.reveal = {
      list.clearance = 80
      if start > 0 { list.contentOffset.y = 300 }
    }
    let update = SceneRevision()
    update.header = .init(revision: 1, whole: 0, roots: 0)
    update.chrome = [.init(node: 20, scroll: 11)]
    _ = try! host.apply(update)
    check(
      list.clearance == 80 && list.contentInsetAdjustmentBehavior == .automatic, "missing first bar"
    )
    check(list.contentOffset.y == CGFloat(expected), "\(name) moved to \(list.contentOffset.y)")
    if name == "rest" {
      var bound = false
      var projected = false
      host.bindPane = {
        bound = true
        return true
      }
      nav.setNavigationBarHidden(true, animated: false)
      nav.reveal = { projected = bound }
      let retry = SceneRevision()
      retry.header = .init(revision: 2, whole: 0, roots: 0)
      _ = try! host.apply(retry)
      check(projected, "pane retry did not bind before chrome")
    }
  }
}
