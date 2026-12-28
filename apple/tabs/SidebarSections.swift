import UIKit

@available(iOS 18.0, *)
@MainActor func sidebarRoots(_ controller: UITabBarController, _ tabs: [UITab]) -> [UITab] {
  tabs + controller.tabs.compactMap { $0 as? UITabGroup }
}

@MainActor func tabSlot(_ host: TabBarHost, _ page: UIViewController?) -> UIViewController? {
  guard let child = page?.children.first, host.slotControllers.contains(child) else { return page }
  return child
}

// UIKit displays the root group's controller for a selected child. Each root needs
// its own controller, so move the existing page between them when selection changes.
@MainActor func sidebarPage(_ view: SessionView, _ slot: UIViewController) -> UIViewController {
  let page = makeTabSlot(view)
  mountSlot(slot, in: page)
  return page
}

@available(iOS 18.0, *)
@MainActor func restoreSidebarSlot(_ host: TabBarHost, _ tab: UITab, _ slot: UIViewController) {
  guard let page = tab.viewController, slot.parent !== page else { return }
  mountSlot(slot, in: page)
  // A press on the current route can leave the revision unchanged.
  DispatchQueue.main.async { [weak host] in
    guard let host, let session = host.sessionView else { return }
    host.sync(on: session)
  }
}

@MainActor private func mountSlot(_ slot: UIViewController, in page: UIViewController) {
  guard slot.parent !== page else { return }
  for child in page.children + [slot] where child.parent != nil {
    child.willMove(toParent: nil)
    child.view.removeFromSuperview()
    child.removeFromParent()
  }
  page.addChild(slot)
  slot.view.frame = page.view.bounds
  slot.view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
  page.view.addSubview(slot.view)
  slot.didMove(toParent: page)
}

@available(iOS 18.0, *)
@MainActor func sidebarDestination(
  _ host: TabBarHost, _ tabs: UITabBarController, _ root: UITab
) -> UITab {
  guard let view = host.sessionView, let scene = view.snapshot,
    let bar: ExactSceneTabBar = scene.row(host.barNode, .tabbar),
    let parent = UInt32(exactly: scene.parent(bar.node))
  else { return root }

  func info(_ id: UInt32, _ mask: UInt32) -> (UInt32, String, String)? {
    guard let row: ExactSceneTabBarItem = scene.row(id, .tabbaritem), row.bar == bar.node,
      row.flags & mask != 0
    else { return nil }
    let raw = stringBytes {
      exact_snapshot_side_text(scene.raw, SceneTable.tabbaritem.rawValue, UInt64(id), $0)
    }
    let (title, path, _) = host.decodeTabBarItemSpec(raw)
    return (row.flags, title, path)
  }

  let location = view.session.map { session in stringBytes { exact_session_url(session, $0) } }
  let modal = scene.entries.contains { $0.modal_group != 0 && $0.presented_stack != 0 }
  var chosen = root
  var groups: [UITabGroup] = []
  let previous = tabs.tabs.compactMap { $0 as? UITabGroup }
  for column in scene.children(parent) where bar.adaptive != 0 && column != bar.node {
    for section in scene.children(column) {
      guard let (flags, label, _) = info(section, 64) else { continue }
      let key = "section-\(section)"
      let group: UITabGroup
      if let old = previous.first(where: { $0.identifier == key }) {
        group = old
        if group.title != label { group.title = label }
      } else {
        let page = makeTabSlot(view)
        group = UITabGroup(
          title: label, image: nil, identifier: key, children: [],
          viewControllerProvider: { _ in page })
        group.sidebarAppearance = .rootSection
        group.preferredPlacement = .sidebarOnly
        if #available(iOS 26.1, *) { group.isCollapsedByDefault = flags & 128 != 0 }
      }
      let retained = Dictionary(uniqueKeysWithValues: group.children.map { ($0.identifier, $0) })
      var links: [UITab] = []
      var actions: [UIAction] = []
      let oldActions = Dictionary(
        uniqueKeysWithValues: group.sidebarActions.map { ($0.identifier, $0) })
      for child in scene.children(section) {
        guard let (bits, title, path) = info(child, 256), let node = scene.node(child) else {
          continue
        }
        let disabled = bits & 2 != 0 || !scene.acceptsTarget(child, generation: node.generation)
        let key = "favorite-\(child)-\(node.generation)"
        let testID = host.tabTestIdentifier(view, child)
        if bits & 512 != 0 {
          let identifier = UIAction.Identifier(key)
          let attributes: UIMenuElement.Attributes = disabled ? .disabled : []
          if let old = oldActions[identifier], old.title == title, old.attributes == attributes,
            old.accessibilityIdentifier == testID
          {
            actions.append(old)
            continue
          }
          let action = UIAction(title: title, identifier: identifier, attributes: attributes) {
            [weak view] _ in
            guard let view, let live = view.snapshot,
              live.acceptsTarget(child, generation: node.generation),
              let row: ExactSceneTabBarItem = live.row(child, .tabbaritem),
              row.flags & (512 | 2) == 512
            else { return }
            view.dispatchPress(child, generation: node.generation, snapshot: live)
          }
          action.accessibilityIdentifier = testID
          actions.append(action)
        } else {
          let tab =
            retained[key]
            ?? UITab(title: title, image: nil, identifier: key) { _ in UIViewController() }
          if tab.title != title { tab.title = title }
          tab.accessibilityIdentifier = testID
          tab.preferredPlacement = .sidebarOnly
          if #available(iOS 18.4, *) { tab.isEnabled = !disabled }
          links.append(tab)
          if modal ? tabs.selectedTab === tab : path == location { chosen = tab }
        }
      }
      if group.children != links { group.children = links }
      if group.sidebarActions != actions { group.sidebarActions = actions }
      groups.append(group)
    }
  }
  if previous != groups { tabs.tabs = tabs.tabs.filter { !($0 is UITabGroup) } + groups }
  if let page = (chosen.parent ?? chosen).viewController {
    mountSlot(
      host.slotControllers[min(Int(bar.selected_index), host.slotControllers.count - 1)], in: page)
  }
  return chosen
}

@available(iOS 18.0, *)
@MainActor func followSidebar(_ host: TabBarHost, _ tab: UITab) {
  guard let view = host.sessionView, let scene = view.snapshot,
    let id = UInt32(tab.identifier.split(separator: "-").dropFirst().first ?? ""),
    let node = scene.node(id), tab.identifier == "favorite-\(id)-\(node.generation)",
    let row: ExactSceneTabBarItem = scene.row(id, .tabbaritem), row.flags & (256 | 512 | 2) == 256,
    scene.acceptsTarget(id, generation: node.generation)
  else { return }
  view.dispatchPress(id, generation: node.generation, snapshot: scene)
}
