import AppKit

@MainActor func restartWindow(_ old: SessionView, _ commands: [(UInt32, UInt32)]) -> Bool {
  guard let path = restartRoute(commands[...]), let window = old.window as? ExactWindow,
    window.sessionView === old, !old.retired
  else { return false }
  let cache = answerCache(old)
  old.retireWindow()
  DispatchQueue.main.async { [weak window, old] in
    guard let window, window.sessionView === old else { return }
    old.isHidden = true
    window.endEditing(for: nil)
    window.undoManager?.removeAllActions()
    window.representedURL = nil
    window.title = macAppName
    window.toolbar = nil
    afterClearingAnswers(cache) { [weak window] cleared in
      guard let window, window.sessionView === old else { return }
      guard cleared else {
        window.contentView = NSTextField(
          wrappingLabelWithString:
            "Cannot clear saved answers. Clear the app cache before signing in.")
        return
      }
      window.contentViewController = nil
      let next = SessionView(
        planData: old.planData, startURL: path, frame: old.frame, appHandle: old.appHandle,
        sessionId: replacementSessionId(window, old.sessionId),
        isPrimary: old.isPrimaryWindow, rooted: old.rootedWindow)
      mountMacSession(next, in: window)
      if next.isPrimaryWindow {
        (NSApp.delegate as? ExactMacAppDelegate)?.replacePrimarySession(next)
      }
      next.isWindowKey = window.isKeyWindow
      installMacWorkspace(window, next)
      next.bootIfNeeded()
    }
  }
  return true
}

@inline(__always) private func answerCache(_: some NSView) -> (DispatchQueue, URL)? { nil }
@inline(__always) private func replacementSessionId(_: some NSWindow, _ old: UInt64) -> UInt64 {
  old + 1
}
