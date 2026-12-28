import UIKit

@MainActor final class RestoringWindowHost: WindowHost {
  let interval = RestorationInterval()

  override func restoreActivity(_ view: SessionView, _ activity: NSUserActivity) -> Bool {
    guard super.restoreActivity(view, activity) else { return false }
    interval.prepareForReturn()
    return true
  }
}

@MainActor func suspendRestoration(_ screen: ScreenController?) {
  (screen?.sessions.first?.windowHost as? RestoringWindowHost)?.interval.prepareForReturn()
}

@MainActor func resumeRestoration(_ screen: ScreenController, _ scene: UIScene) {
  guard #available(iOS 27.0, *) else { return }
  // UIKit only accepts an extension inside the scene transition. Its first layout can come later.
  if screen.restorationActivity != nil, screen.sessions.isEmpty {
    screen.view.layoutIfNeeded()
    screen.sessions.first?.syncWindowAuthFence()
  }
  guard let view = screen.sessions.first, let host = view.windowHost as? RestoringWindowHost,
    let session = view.session
  else { return }
  host.interval.enter(
    exact_session_restoration_ticket(session), extend: { scene.extendStateRestoration() },
    complete: { scene.completeStateRestoration() })
}

@MainActor func settleRestoration(_ view: SessionView) {
  guard let host = view.windowHost as? RestoringWindowHost, host.interval.waiting,
    let session = view.session
  else { return }
  host.interval.applied(exact_session_restoration_ticket(session))
}

extension SceneDelegate {
  func sceneDidEnterBackground(_ scene: UIScene) {
    suspendRestoration(window?.rootViewController as? ScreenController)
  }
}
