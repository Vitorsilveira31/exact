import ExactBackgroundAdapter
import Foundation
import UIKit

/// iOS gives a refresh task the same time.
private let wakeSeconds = 30.0

/// Run one app source outside the system's own tasks, while iOS keeps the app running.
@MainActor
func exactRunWake(
  _ id: String, on queue: DispatchQueue,
  _ run: @escaping @Sendable (ExactBackgroundWakeContext) -> ExactBackgroundHandlerOutcome
) async -> Bool {
  let wake = ExactBackgroundWakeContext(moduleTask: id)
  let app = UIApplication.shared
  var time = UIBackgroundTaskIdentifier.invalid
  // iOS ends an app that keeps this open after its time.
  let end = {
    if time != .invalid { app.endBackgroundTask(time) }
    time = .invalid
  }
  time = app.beginBackgroundTask(withName: id) {
    wake.expire()
    end()
  }
  defer { end() }
  return await withCheckedContinuation { reply in
    queue.async {
      let limit = DispatchWorkItem { wake.expire() }
      DispatchQueue.global().asyncAfter(deadline: .now() + wakeSeconds, execute: limit)
      let outcome = wake.isAuthorized ? run(wake) : .retry
      limit.cancel()
      reply.resume(returning: outcome == .done && wake.isAuthorized)
    }
  }
}
