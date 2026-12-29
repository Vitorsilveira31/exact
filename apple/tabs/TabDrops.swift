import UIKit

/// The tab that a drag is over, and where it was.
private final class TabDrag {
  static let key = unsafeBitCast(TabDrag.self, to: UnsafeRawPointer.self)
  weak var session: UIDropSession?
  let frame: CGRect
  let node: UInt32
  let generation: UInt32

  init(_ session: UIDropSession, _ frame: CGRect, _ node: ExactSceneNode) {
    (self.session, self.frame) = (session, frame)
    (self.node, self.generation) = (node.node, node.generation)
  }
}

extension TabBarHost {
  /// The path of a drag over a tab. When the tab goes away, another can take its place under the
  /// finger. It is no target before the drag leaves that place.
  fileprivate func path(
    _ item: ItemSpec, _ frame: CGRect?, _ transfer: LocalLinkTransfer, _ session: UIDropSession,
    _ scene: Snapshot, drops: Bool
  ) -> DropPath {
    var path = DropPath(hitRoot: true)
    guard let host = sessionView, let window = tabController?.view.window,
      let node = scene.node(item.node)
    else { return path }
    let point = session.location(in: window)
    var drag = objc_getAssociatedObject(self, TabDrag.key) as? TabDrag
    if !drops, drag?.session !== session || drag?.frame.contains(point) != true {
      drag = TabDrag(session, frame ?? CGRect(origin: point, size: .zero), node)
      objc_setAssociatedObject(self, TabDrag.key, drag, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
    guard drag?.node == node.node, drag?.generation == node.generation else { return path }
    let origin = frame?.origin ?? point
    path.include(node.node, scene, transfer, client: host.convert(point, from: window)) {
      CGPoint(x: point.x - origin.x, y: point.y - origin.y)
    }
    return path
  }

  @available(iOS 18.0, *)
  private func path(
    _ tab: UITab, _ transfer: LocalLinkTransfer, _ session: UIDropSession, _ scene: Snapshot,
    drops: Bool
  ) -> DropPath {
    guard let controller = tabController, let window = controller.view.window,
      let index = controller.tabs.firstIndex(of: tab), currentItems.indices.contains(index)
    else { return DropPath(hitRoot: true) }
    return path(
      currentItems[index], tab.frame(in: window), transfer, session, scene, drops: drops)
  }

  @available(iOS 18.0, *)
  func tabBarController(
    _ controller: UITabBarController, tab: UITab,
    operationForAcceptingItemsFrom session: any UIDropSession
  ) -> UIDropOperation {
    guard let host = sessionView, let item = host.localItem(session, over: self),
      let scene = host.snapshot
    else { return .cancel }
    let path = path(tab, item, session, scene, drops: false)
    item.propose(path, on: host, root: self, scene: scene)
    return path.receiver == nil ? .cancel : item.operation
  }

  @available(iOS 18.0, *)
  func tabBarController(
    _ controller: UITabBarController, tab: UITab, acceptItemsFrom session: any UIDropSession
  ) {
    sessionView?.performLocalDrop(session) { item, scene in
      self.path(tab, item, session, scene, drops: true)
    }
  }
}

/// The path of a drag over the bar of an iPhone, which has no callback for a drop.
@MainActor func tabDropPath(
  _ host: SessionView, _ transfer: LocalLinkTransfer, _ session: UIDropSession,
  _ scene: Snapshot, drops: Bool
) -> DropPath? {
  guard let tabs = TabBarHost.attached(to: host), let window = tabs.tabController?.view.window
  else { return nil }
  let point = session.location(in: window)
  guard let (item, frame) = tabs.tab(at: point) else {
    let drag = objc_getAssociatedObject(tabs, TabDrag.key) as? TabDrag
    if !drops, drag?.frame.contains(point) == false {
      objc_setAssociatedObject(tabs, TabDrag.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
    return nil
  }
  return tabs.path(item, frame, transfer, session, scene, drops: drops)
}

/// UIKit opens a tab that a drag rests on, and then again and again. A press on the shown tab would
/// close the screens in it.
@MainActor func dragRests(_ tabs: TabBarHost) -> Bool {
  guard let drag = objc_getAssociatedObject(tabs, TabDrag.key) as? TabDrag,
    let session = drag.session
  else { return false }
  return tabs.sessionView?.localItem(session) != nil
}
