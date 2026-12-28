import ExactAppModules
import ExactModules
import UserNotifications

extension UNNotificationResponse {
  public var exactReminderPath: String? { nil }
}

/// The provider of an app that does not call `scheduleLocal`.
final class ExactNotificationsModule: ExactModule {
  var cancelPush: (() -> Void)?

  /// An earlier version of the app can have left a reminder with a time. The identifier is that of
  /// `exactAppReminder` in `ExactNotifications.swift`, which this app does not link.
  func withdraw(_ id: String, _: CallContext) throws {
    let center = UNUserNotificationCenter.current()
    center.removePendingNotificationRequests(withIdentifiers: ["exact.app.\(id)"])
    center.removeDeliveredNotifications(withIdentifiers: ["exact.app.\(id)"])
  }

  override func destroy() {
    cancelPush?()
  }
}
