import UIKit

@available(iOS 18.0, *)
@MainActor func compactDestination(
  _ host: TabBarHost, _ tabs: UITabBarController, _ root: UITab
) -> UITab {
  guard let scene = host.sessionView?.snapshot else { return root }
  var identifiers: [String] = []
  var destination = root
  let roots = tabs.tabs
  for (item, tab) in zip(host.currentItems, roots) {
    let row: ExactSceneTabBarItem? = scene.row(item.node, .tabbaritem)
    let parent = Int((row?.flags ?? 0) >> 16) - 1
    if host.currentItems.indices.contains(parent), roots.indices.contains(parent) {
      if tab === root && tabs.traitCollection.horizontalSizeClass == .compact {
        destination = roots[parent]
      }
    } else {
      identifiers.append(tab.identifier)
    }
  }
  let filter =
    tabs.traitCollection.horizontalSizeClass == .compact
      && identifiers.count < host.currentItems.count ? identifiers : nil
  if tabs.compactTabIdentifiers != filter { tabs.compactTabIdentifiers = filter }
  return destination
}

@available(iOS 18.0, *)
@MainActor func observeCompactTabs(_ host: TabBarHost, _ tabs: UITabBarController) {
  tabs.registerForTraitChanges([UITraitHorizontalSizeClass.self]) {
    [weak host] (controller: UITabBarController, _: UITraitCollection) in
    guard let host, controller === host.tabController, let session = host.sessionView else {
      return
    }
    host.sync(on: session)
  }
}
