import UIKit

/// Give the session the state of its window's scene before it opens, then each change
/// (LLP 1212.003 D3). A scene launched in the background opens hidden.
@MainActor
func followPage(_ screen: UIViewController, _ view: SessionView) {
  guard let scene = screen.view.window?.windowScene else { return }
  let names = [
    UIScene.willEnterForegroundNotification, UIScene.didActivateNotification,
    UIScene.willDeactivateNotification, UIScene.didEnterBackgroundNotification,
  ]
  for name in names {
    NotificationCenter.default.addObserver(
      view, selector: #selector(SessionView.pageChanged(_:)), name: name, object: scene)
  }
  let state = scene.activationState
  view.publishPage(focused: state == .foregroundActive, hidden: state == .background)
}

extension SessionView {
  // A scene can still report its earlier state here, so read the notification's name.
  @objc fileprivate func pageChanged(_ change: Notification) {
    publishPage(
      focused: change.name == UIScene.didActivateNotification,
      hidden: change.name == UIScene.didEnterBackgroundNotification)
  }

  fileprivate func publishPage(focused: Bool, hidden: Bool) {
    guard let session else { return }
    switch setSessionPage(session, focused, hidden) {
    case 0: break
    case 1: take()
    default: refuse(sessionError())
    }
  }
}
