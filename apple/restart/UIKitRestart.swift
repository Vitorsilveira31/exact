import UIKit

@MainActor func restartWindow(_ old: SessionView, _ commands: ArraySlice<(UInt32, UInt32)>) -> Bool
{
  guard let path = restartRoute(commands) else { return false }
  DispatchQueue.main.async { [weak old] in
    guard let old, old.session != nil, let screen = restartWindowOwner(old) else { return }
    let replace: @MainActor @Sendable () -> Void = {
      guard old.session != nil, let index = screen.sessions.firstIndex(where: { $0 === old })
      else { return }
      old.endEditing(true)
      old.undoManager?.removeAllActions()
      screen.restorationActivity = nil
      let cache = answerCache(old)
      old.dispose()
      old.removeFromSuperview()
      afterClearingAnswers(cache) { [weak screen] cleared in
        guard let screen, screen.view.window != nil, screen.sessions.indices.contains(index),
          screen.sessions[index] === old
        else { return }
        guard cleared else {
          let label = UILabel(frame: screen.view.safeAreaLayoutGuide.layoutFrame)
          label.numberOfLines = 0
          label.text = "Cannot clear saved answers. Clear the app cache before signing in."
          screen.view.addSubview(label)
          return
        }
        prepareAppTransport(screen, restartingAt: path)
        screen.mountSessions(index..<(index + 1), location: path) { _ in old.frame }
      }
    }
    if screen.presentedViewController == nil {
      replace()
    } else {
      screen.dismiss(animated: false, completion: replace)
    }
  }
  return true
}

@MainActor private func restartWindowOwner(_ old: SessionView) -> ScreenController? {
  #if NAVIGATION
    let window = old.window ?? old.modals.presentedWindow
  #else
    let window = old.window
  #endif
  return window?.rootViewController as? ScreenController
}

@inline(__always) private func answerCache(_: some UIView) -> (DispatchQueue, URL)? { nil }
