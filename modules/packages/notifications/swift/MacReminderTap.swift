import AppKit
import ExactNotifications
import UserNotifications

private func reminderClick(_: some NSObject) -> (@MainActor @Sendable (NSObject, Bool) -> Void)? {
  nil
}

extension ExactMacAppDelegate: UNUserNotificationCenterDelegate {
  nonisolated func userNotificationCenter(
    _ center: UNUserNotificationCenter, didReceive response: UNNotificationResponse,
    withCompletionHandler completion: @escaping @Sendable () -> Void
  ) {
    let path = response.exactReminderPath
    let click = reminderClick(response)
    Task { @MainActor in
      defer { completion() }
      if let click {
        click(self, false)
      } else if let path {
        openMacProtocol(self, path)
      } else {
        return
      }
      if let hidden = keptWindow.window { showMacWindow(hidden) }
    }
  }
}
