import UIKit

// The navigation bar can pop a route before the page gets Escape.
private final class ActionNavigationBar: IdentifiedNavigationBar {
  override func accessibilityPerformEscape() -> Bool {
    (delegate as? RouteStack)?.accessibilityPerformEscape() == true
      || super.accessibilityPerformEscape()
  }

  override func accessibilityPerformMagicTap() -> Bool {
    (delegate as? RouteStack)?.accessibilityPerformMagicTap() == true
  }
}

// A modal's bars reach the stack without passing through the session view.
class RouteStack: UINavigationController {
  override init(navigationBarClass: AnyClass? = nil, toolbarClass: AnyClass? = nil) {
    super.init(navigationBarClass: ActionNavigationBar.self, toolbarClass: toolbarClass)
  }

  required init?(coder: NSCoder) { return nil }

  private var actionPage: SceneContent? { topViewController?.viewIfLoaded as? SceneContent }

  override func accessibilityPerformEscape() -> Bool {
    actionPage?.accessibilityPerformEscape() == true
  }

  override func accessibilityPerformMagicTap() -> Bool {
    actionPage?.accessibilityPerformMagicTap() == true
  }
}
