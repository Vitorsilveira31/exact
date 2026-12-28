import UIKit

/// `ContextClick` replaces this for an app with an action on a tab.
@MainActor private func tabContextValue(_: some UIView) -> String { "" }

private final class TabMenu: LinkMenu {
  weak var tabs: TabBarHost?

  /// UIKit draws the tab, so the menu has no view of the scene.
  override func source(_ host: SessionView) -> ExactSceneNode? {
    guard let item = tabs?.currentItems.first(where: { $0.node == id }), !item.disabled,
      let scene = host.snapshot, scene.acceptsTarget(id, generation: generation),
      let binding: ExactSceneContextMenu = scene.row(id, .contextmenu)
    else { return nil }
    return scene.node(binding.target)
  }

  override func action(_ host: SessionView, _ point: CGPoint) -> (UInt32, String)? {
    guard let node = host.snapshot?.node(id), node.flags & SceneFlag.nativeContextMenu != 0
    else { return nil }
    return (id, tabContextValue(host))
  }
}

/// Opens the menu that a native tab names in `contextPopover`. The sidebar asks its delegate for
/// the menu of a row. No bar asks, so an interaction on the whole controller finds the tab.
@MainActor
final class TabMenus: NSObject, UIContextMenuInteractionDelegate {
  private static let key = unsafeBitCast(TabMenus.self, to: UnsafeRawPointer.self)
  private weak var tabs: TabBarHost?
  // The actions of the shown menu ask it whether they still hold.
  private var opened: TabMenu?
  private var shown = CGRect.zero

  static func of(_ tabs: TabBarHost) -> TabMenus {
    if let menus = objc_getAssociatedObject(tabs, key) as? TabMenus { return menus }
    let menus = TabMenus()
    menus.tabs = tabs
    objc_setAssociatedObject(tabs, key, menus, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return menus
  }

  func open(_ id: UInt32) -> UIContextMenuConfiguration? {
    guard let tabs, let host = tabs.sessionView, let scene = host.snapshot,
      let node = scene.node(id)
    else { return nil }
    let menu = TabMenu(host, node)
    menu.tabs = tabs
    guard let opening = menu.opening(host, .zero) else { return nil }
    opened = menu
    let configuration = UIContextMenuConfiguration(identifier: opening.id, previewProvider: nil) {
      [weak host] _ in host.flatMap { LinkMenu.menu($0, menu, opening.provider) }
    }
    let binding: ExactSceneContextMenu? = scene.row(id, .contextmenu)
    configuration.preferredMenuElementOrder = menuElementOrder(binding?.menu_order)
    return configuration
  }

  func contextMenuInteraction(
    _ interaction: UIContextMenuInteraction, configurationForMenuAtLocation location: CGPoint
  ) -> UIContextMenuConfiguration? {
    guard let view = interaction.view, let found = tabs?.tab(at: view.convert(location, to: nil))
    else { return nil }
    shown = view.convert(found.frame, from: nil)
    return open(found.item.node)
  }

  /// Without a preview UIKit lifts the view of the interaction, which is the whole page.
  func contextMenuInteraction(
    _ interaction: UIContextMenuInteraction, configuration: UIContextMenuConfiguration,
    highlightPreviewForItemWithIdentifier identifier: NSCopying
  ) -> UITargetedPreview? {
    guard let view = interaction.view,
      let tab = view.resizableSnapshotView(
        from: shown, afterScreenUpdates: false, withCapInsets: .zero)
    else { return nil }
    let parameters = UIPreviewParameters()
    parameters.backgroundColor = .clear
    parameters.visiblePath = UIBezierPath(
      roundedRect: tab.bounds, cornerRadius: tab.bounds.height / 2)
    let target = UIPreviewTarget(
      container: view, center: CGPoint(x: shown.midX, y: shown.midY))
    return UITargetedPreview(view: tab, parameters: parameters, target: target)
  }
}

@MainActor func bindTabMenus(_ tabs: TabBarHost) {
  guard let controller = tabs.tabController, let root = controller.view else { return }
  let menus = TabMenus.of(tabs)
  if !root.interactions.contains(where: { ($0 as? UIContextMenuInteraction)?.delegate === menus }) {
    root.addInteraction(UIContextMenuInteraction(delegate: menus))
  }
  if #available(iOS 18.0, *), controller.sidebar.delegate == nil {
    controller.sidebar.delegate = tabs.sessionView
  }
}

@available(iOS 18.0, *)
extension SessionView {
  func tabBarController(
    _ controller: UITabBarController, sidebar: UITabBarController.Sidebar,
    contextMenuConfigurationFor tab: UITab
  ) -> UIContextMenuConfiguration? {
    guard let tabs = TabBarHost.attached(to: self), tabs.tabController === controller,
      let index = controller.tabs.firstIndex(of: tab), tabs.currentItems.indices.contains(index)
    else { return nil }
    return TabMenus.of(tabs).open(tabs.currentItems[index].node)
  }
}
