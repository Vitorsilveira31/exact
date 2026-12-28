import ExactAppModules
import ExactModules
import ObjectiveC
import UserNotifications

/// Writes the number on the app's icon. A call waits for the one before it, because the first
/// can wait for the person's answer.
@MainActor private final class AppBadge {
  private static let key = unsafeBitCast(AppBadge.self, to: UnsafeRawPointer.self)
  private var last: Task<Void, any Error>?

  static func of(_ module: ExactNotificationsModule) -> AppBadge {
    if let badge = objc_getAssociatedObject(module, key) as? AppBadge { return badge }
    let badge = AppBadge()
    objc_setAssociatedObject(module, key, badge, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return badge
  }

  func show(_ count: Int64) async throws {
    let before = last
    let write = Task {
      _ = await before?.result
      try await Self.write(Int(count))
    }
    last = write
    try await write.value
  }

  private static func write(_ count: Int) async throws {
    let center = UNUserNotificationCenter.current()
    if count > 0 {
      // The system asks the person once, and answers a later request itself. A reminder and a push
      // ask for the same three.
      _ = try await center.requestAuthorization(options: [.alert, .sound, .badge])
    }
    guard await center.notificationSettings().badgeSetting == .enabled else {
      // Without the permission the icon has no number to clear.
      if count == 0 { return }
      throw ModuleCallError.permissionDenied(detail: "Badges are off for this app in Settings.")
    }
    try await center.setBadgeCount(count)
  }
}

extension ExactNotificationsModule {
  func setAppBadge(
    context call: CallContext, args: ExactNotifications_SetAppBadgeArgs
  ) async throws {
    try args.validate()
    try await AppBadge.of(self).show(args.count)
  }

  func clearAppBadge(
    context call: CallContext, args: ExactNotifications_ClearAppBadgeArgs
  ) async throws {
    try await AppBadge.of(self).show(0)
  }
}
