import AppKit
import ExactNotifications
import UserNotifications

/// The reminder router, which the first window installs, hands this delegate each tap that opens
/// a page.
extension ExactMacAppDelegate: UNUserNotificationCenterDelegate {
  nonisolated func userNotificationCenter(
    _ center: UNUserNotificationCenter, didReceive response: UNNotificationResponse,
    withCompletionHandler completion: @escaping @Sendable () -> Void
  ) {
    let path = response.exactReminderPath
    Task { @MainActor in
      defer { completion() }
      guard let path else { return }
      openMacProtocol(self, path)
      if let hidden = keptWindow.window { showMacWindow(hidden) }
    }
  }
}
