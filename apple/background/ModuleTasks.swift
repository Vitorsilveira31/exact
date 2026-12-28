import ExactBackgroundAdapter
import ExactModules
import UIKit

/// iOS gives a refresh task the same time.
private let moduleTaskSeconds = 30.0

/// Let the modules made at launch run the tasks of kind `module`, one at a time (LLP 1266.003 D2).
@MainActor
func exactServeModuleTasks(
  _ app: AppDelegate, _ handlers: [String: String],
  invokeHandler: @escaping ExactBackgroundRunHandler
) {
  let queue = DispatchQueue(label: "exact.background.module", qos: .utility)
  AppModuleHost.owned(by: app).forEachModule { module in
    module.context.backgroundTask = { id in
      guard let handler = handlers[id] else {
        NSLog("Exact: app.json declares no background task %@ of kind \"module\".", id)
        return false
      }
      return await runModuleTask(id, on: queue) { invokeHandler(handler, $0) }
    }
  }
}

@MainActor
private func runModuleTask(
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
      DispatchQueue.global().asyncAfter(deadline: .now() + moduleTaskSeconds, execute: limit)
      let outcome = wake.isAuthorized ? run(wake) : .retry
      limit.cancel()
      reply.resume(returning: outcome == .done && wake.isAuthorized)
    }
  }
}
