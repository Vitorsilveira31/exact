import UIKit

// Read the current checkmarks when UIKit opens the menu. A change to a
// collection does not replace the bar button or interrupt its presentation.
@MainActor
func barMenu(_ host: SessionView, _ id: UInt32, _ item: UIBarButtonItem) -> UIMenu? {
  guard let scene = host.snapshot, let target = menuTarget(scene, id) else { return nil }
  orderBarMenu(scene, id, item)
  let deferred = UIDeferredMenuElement.uncached { [weak host, weak item] complete in
    let revision = host?.snapshot?.header.revision
    let items = barMenuElements(host, id, item)
    complete(items)
    if let host, let window = host.window,
      let (owner, _) = host.sharingBarItem(id, in: window),
      let navigation = owner.navigationController
    {
      let bar: UIView =
        owner.toolbarItems?.contains(where: { $0 === item }) == true
        ? navigation.toolbar : navigation.navigationBar
      let open = OpenMenu(host, nil, items) { [weak item] host in
        guard let host, let scene = host.snapshot, let target = menuTarget(scene, id) else {
          return (nil, [])
        }
        return (menuTitle(scene, target), barMenuElements(host, id, item))
      }
      // UIKit installs the menu after the provider returns.
      DispatchQueue.main.async { [weak open, weak bar, weak host] in
        guard let open, let host, OpenMenu.of(host) === open, let bar else { return }
        open.interaction = presentingMenu(bar)
        if revision != host.snapshot?.header.revision {
          open.interaction?.updateVisibleMenu { open.refresh(host, $0) }
        }
      }
    }
  }
  return UIMenu(title: menuTitle(scene, target), children: [deferred])
}

/// Which touch opens the button's menu, beside the flags of its row. A change makes a new item.
@MainActor
func barMenuFlag(_ host: SessionView, _ id: UInt32) -> UInt32 {
  guard let scene = host.snapshot, menuTarget(scene, id) != nil else { return 0 }
  return holdMenu(scene, id) == nil ? barMenuTap : 1 << 31
}

@MainActor
private func orderBarMenu(_ scene: Snapshot, _ id: UInt32, _ item: UIBarButtonItem) {
  let order = menuElementOrder(scene, id)
  if item.preferredMenuElementOrder != order { item.preferredMenuElementOrder = order }
}

// A bar item stays while its menu's title or order changes.
@MainActor
func refreshBarMenus(_ host: SessionView) {
  guard let scene = host.snapshot else { return }
  for (id, item) in host.projectedBarItems {
    guard let menu = item.menu else { continue }
    guard let target = menuTarget(scene, id) else {
      item.preferredMenuElementOrder = .automatic
      continue
    }
    let titled = menu.titled(menuTitle(scene, target))
    if titled !== menu { item.menu = titled }
    orderBarMenu(scene, id, item)
  }
}

@MainActor
func barMenuElements(_ host: SessionView?, _ id: UInt32, _ item: UIBarButtonItem?)
  -> [UIMenuElement]
{
  guard let host, let item, let window = host.window,
    let (controller, button) = host.sharingBarItem(id, in: window), button === item,
    let snapshot = host.snapshot, let parent = snapshot.node(id),
    let target = menuTarget(snapshot, id), let menu = snapshot.node(target)
  else { return [] }
  let pop = snapshot.inert(menu.node) ? BarPop(host, controller) : nil
  let opening = snapshot.header
  return menuElements(host, snapshot, menu, of: id, pop: pop?.select) {
    [weak host, weak item] live in
    guard let host, let item, item.isEnabled, let window = host.window,
      live.header.session == opening.session, live.header.generation == opening.generation,
      host.sharingBarItem(id, in: window)?.1 === item
    else { return false }
    return live.acceptsTarget(id, generation: parent.generation) && menuTarget(live, id) == target
  }
}

// A bar item has no view of its own. UIKit calls the update block only for the
// interaction presenting a menu. Look it up once when the deferred rows arrive.
@MainActor
private func presentingMenu(_ view: UIView) -> UIContextMenuInteraction? {
  for case let menu as UIContextMenuInteraction in view.interactions {
    var visible = false
    menu.updateVisibleMenu {
      visible = true
      return $0
    }
    if visible { return menu }
  }
  for child in view.subviews {
    if let menu = presentingMenu(child) { return menu }
  }
  return nil
}
