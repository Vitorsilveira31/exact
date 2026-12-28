import ExactAppModules
import ExactModules
import Foundation

enum WatchRequest: Sendable {
  case start(CallContext, String, Data)
  case cancel(UInt64)
}

enum WatchReply: Sendable {
  case sample(UInt64, Data)
  case finish(UInt64, Bool, Data)
}

@MainActor
final class WatchProviders {
  private var instances = [ObjectIdentifier: ExactModule]()

  func instance(_ type: ExactModule.Type) -> ExactModule {
    let key = ObjectIdentifier(type)
    if let provider = instances[key] { return provider }
    let provider = type.init(context: ExactModuleContext())
    instances[key] = provider
    return provider
  }

  func close() {
    for provider in instances.values { provider.destroy() }
    instances.removeAll()
  }
}

// A suspended provider must not keep its own cancellation handle alive.
@MainActor
final class WatchModules {
  private let providers = WatchProviders()
  private(set) var tasks = [UInt64: Task<Void, Never>]()

  isolated deinit { close() }

  func close() {
    for task in tasks.values { task.cancel() }
    tasks.removeAll()
    providers.close()
  }

  func run(_ requests: [WatchRequest], post: @escaping @MainActor (WatchReply) async -> Bool) {
    for request in requests {
      switch request {
      case .cancel(let id):
        tasks.removeValue(forKey: id)?.cancel()
      case .start(let context, let target, let bytes):
        let id = context.requestId
        tasks[id] = Task { [weak self, providers] in
          guard !Task.isCancelled else { return }
          defer { self?.tasks[id] = nil }
          do {
            let data = try await providers.invoke(
              target, context, bytes,
              { sample in
                guard !Task.isCancelled else { return false }
                let accepted = await post(.sample(id, sample))
                if !accepted { self?.tasks[id]?.cancel() }
                return accepted
              })
            guard !Task.isCancelled else { return }
            _ = await post(.finish(id, true, data))
          } catch {
            guard !Task.isCancelled else { return }
            let reason: String
            switch error {
            case let refusal as _ExactUnsafeInteger: reason = "unsafeInteger\0\(refusal.message)"
            case ModuleCallError.busy: reason = "busy"
            case ModuleCallError.invalidArgument: reason = "invalidArgument"
            case ModuleCallError.permissionDenied: reason = "PermissionDenied"
            default: reason = ""
            }
            _ = await post(.finish(id, false, Data(reason.utf8)))
          }
        }
      }
    }
  }
}
