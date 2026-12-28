import ExactAppModules
import ExactModules

/// Shared by the providers with and without `scheduleLocal`.
extension ExactNotificationsModule {
  func cancelLocal(
    context call: CallContext, args: ExactNotifications_CancelLocalArgs
  ) async throws {
    try args.validate()
    try withdraw(args.id, call)
  }
}
