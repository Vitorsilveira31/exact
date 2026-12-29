import UIKit

// The sidebar has one delegate. A visibility change can affect both input and geometry.
@available(iOS 18.0, *)
extension SessionView {
  func tabBarController(
    _ tabs: UITabBarController, sidebarVisibilityWillChange sidebar: UITabBarController.Sidebar,
    animator: any UITabBarController.Sidebar.Animating
  ) {
    syncSidebarVisibility(self)
    animator.addCompletion { [weak self] in
      guard let self else { return }
      syncSidebarVisibility(self)
      reportTabPresentation(self)
    }
  }
}

@inline(__always) private func syncSidebarVisibility(_: some UIView) {}
@inline(__always) private func reportTabPresentation(_: some UIView) {}
