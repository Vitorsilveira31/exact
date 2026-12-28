import UIKit

// The sidebar has one delegate. `TabMenus` and `TabSidebar` each add a callback to it.
@available(iOS 18.0, *)
extension SessionView: UITabBarController.Sidebar.Delegate {}
