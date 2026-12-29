import UIKit

/// `toolbarPlacement="sidebar-adaptable"` lets a person turn a wide window's tab bar into a
/// sidebar. UIKit shows the ordinary bar where it has no room for one.
@available(iOS 18.0, *)
@MainActor func placeTabs(_ tabs: UITabBarController, _ bar: ExactSceneTabBar) {
  let mode: UITabBarController.Mode = bar.adaptive == 0 ? .tabBar : .tabSidebar
  if tabs.mode != mode { tabs.mode = mode }
  guard tabs.customizationIdentifier == nil else { return }
  // The app decides which tabs exist and their order. UIKit offers to edit other placements.
  for tab in tabs.tabs where mode == .tabSidebar && !(tab is UISearchTab) && !(tab is UITabGroup) {
    if tab.preferredPlacement != .fixed { tab.preferredPlacement = .fixed }
  }
}

/// A person's sidebar and each tab's navigation stack outlast a change of the tabs beside them.
@MainActor func keepsTabs(_ bar: ExactSceneTabBar) -> Bool {
  guard #available(iOS 18.0, *) else { return false }
  return bar.adaptive != 0
}
