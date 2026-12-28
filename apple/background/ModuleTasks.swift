import ExactBackgroundAdapter
import ExactModules
import Foundation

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
      return await exactRunWake(id, on: queue) { invokeHandler(handler, $0) }
    }
  }
}
