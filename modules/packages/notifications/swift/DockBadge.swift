import AppKit
import ExactAppModules
import ExactModules

extension ExactNotificationsModule {
  func setAppBadge(
    context call: CallContext, args: ExactNotifications_SetAppBadgeArgs
  ) async throws {
    try args.validate()
    NSApplication.shared.dockTile.badgeLabel = args.count == 0 ? nil : args.count.formatted()
  }

  func clearAppBadge(
    context call: CallContext, args: ExactNotifications_ClearAppBadgeArgs
  ) async throws {
    NSApplication.shared.dockTile.badgeLabel = nil
  }
}
