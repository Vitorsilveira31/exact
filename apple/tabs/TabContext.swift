import UIKit

extension TabBarHost {
  @available(iOS 17.0, *)
  func barItemFrames(in tabs: UITabBarController, window: UIWindow) -> [CGRect?] {
    authoredItems(in: tabs)?.map { $0?.frame(in: window) } ?? []
  }

  /// The tab that UIKit draws at a point of the window, with its frame there. UIKit gives a tab no
  /// view, and none of its bars has a callback for a long press.
  func tab(at place: CGPoint) -> (item: ItemSpec, frame: CGRect)? {
    guard #available(iOS 17.0, *), let tabs = tabController, let root = tabs.viewIfLoaded,
      let window = root.window, let hit = window.hitTest(place, with: nil),
      hit.isDescendant(of: root),
      !slotControllers.contains(where: { $0.viewIfLoaded.map(hit.isDescendant(of:)) == true })
    else { return nil }
    var frames: [CGRect?] = []
    if #available(iOS 18.0, *) {
      frames = tabs.tabs.map { $0.frame(in: window) }
    } else {
      frames = barItemFrames(in: tabs, window: window)
    }
    for (item, frame) in zip(currentItems, frames) {
      if let frame, frame.contains(place) { return (item, frame) }
    }
    return nil
  }
}

/// The tab under a long press or a secondary click, for `ContextClick`.
@MainActor func contextTab(_ host: SessionView, _ place: CGPoint) -> (id: UInt32, frame: CGRect)? {
  TabBarHost.attached(to: host)?.tab(at: place).map { ($0.item.node, $0.frame) }
}
