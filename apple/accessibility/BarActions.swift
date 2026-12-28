import UIKit

extension SessionView {
  fileprivate func showsActionItem(_ id: UInt32, in container: UIView) -> Bool {
    guard let item = projectedBarItems[id] as? ProjectedBarButton, item.isEnabled,
      let page = item.owner, let nav = page.navigationController,
      nav.topViewController === page, nav.transitionCoordinator == nil,
      page.viewIfLoaded?.isDescendant(of: container) == true
    else { return false }
    if page.toolbarItems?.contains(item) == true { return !nav.isToolbarHidden }
    let bar = page.navigationItem
    return !nav.isNavigationBarHidden
      && (bar.leftBarButtonItems?.contains(item) == true
        || bar.rightBarButtonItems?.contains(item) == true)
  }
}
