import BackgroundTasks
import ExactAppModules
import ExactBackgroundAdapter
import ExactModules
import UIKit

/// Passes a page's calls to the coordinator that the app started before its first scene. The
/// schedules belong to the app, so closing the page changes none of them (LLP 1266.003 D4).
final class ExactBackgroundModule: ExactModule {
  /// The coordinator writes a file and waits for the system. One queue keeps the calls in order.
  private let queue = DispatchQueue(label: "exact.background.calls", qos: .userInitiated)

  func queryAvailability(
    context _: CallContext, args _: ExactBackground_QueryAvailabilityArgs
  ) async throws -> BackgroundAvailability {
    BackgroundAvailability(supported: true, lifetime: .systemRelaunch)
  }

  func registerSync(
    context _: CallContext, args: ExactBackground_RegisterSyncArgs
  ) async throws -> Bool {
    try await schedule {
      try $0.registerSync(
        .init(taskId: args.taskId, accountId: "default", minIntervalMs: args.minIntervalMs))
      return true
    }
  }

  func requestSync(
    context _: CallContext, args: ExactBackground_RequestSyncArgs
  ) async throws -> Bool {
    try await schedule {
      try $0.requestSync(
        .init(taskId: args.taskId, accountId: "default", minDelayMs: args.minDelayMs ?? 0))
      return true
    }
  }

  func unregisterSync(
    context _: CallContext, args: ExactBackground_UnregisterSyncArgs
  ) async throws -> Bool {
    try await schedule {
      do {
        return try $0.unregisterSync(taskId: args.taskId)
      } catch BGTaskScheduler.Error.unavailable {
        // The task is gone. iOS refused the request for the other tasks that share its slot.
        return true
      }
    }
  }

  private func schedule(
    _ change: @escaping @Sendable (ExactBackgroundCoordinator) throws -> Bool
  ) async throws -> Bool {
    guard let coordinator = ExactBackgroundCoordinator.serving(UIApplication.shared.delegate)
    else { throw ModuleCallError.declaredRefusal(reason: "The app declares no scheduled task.") }
    return try await withCheckedThrowingContinuation { reply in
      queue.async {
        do {
          reply.resume(returning: try change(coordinator))
        } catch BGTaskScheduler.Error.unavailable {
          // The person turned Background App Refresh off, or this is the Simulator.
          reply.resume(
            throwing: ModuleCallError.permissionDenied(
              detail: "iOS schedules no background work for this app."))
        } catch {
          reply.resume(throwing: error)
        }
      }
    }
  }
}
