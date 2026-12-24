import ExactAppModules
import ExactModules
import Foundation
internal import ModuleNameRust

/// A provider written in Rust. The build puts the package's names in place of `ModuleName`,
/// `ModuleClass` and `module-folder`. `module_worker.rs` runs the calls on a thread of its own.
@MainActor
final class ModuleClass: ExactModule {
  private var worker: UInt64?

  fileprivate func run(_ operation: String, _ ticket: UInt64, _ fields: Data) async throws -> Data {
    let worker = self.worker ?? open()
    return try await withTaskCancellationHandler {
      try await withCheckedThrowingContinuation { continuation in
        let reply = Unmanaged.passRetained(RustReply(continuation)).toOpaque()
        Data(operation.utf8).withUnsafeBytes { operation in
          fields.withUnsafeBytes { fields in
            exact_module_ModuleName_call(
              worker, ticket, operation.bindMemory(to: UInt8.self).baseAddress, operation.count,
              fields.bindMemory(to: UInt8.self).baseAddress, fields.count, reply, answer)
          }
        }
        // The handler below finds no call when the task ended before this line.
        if Task.isCancelled { exact_module_ModuleName_cancel(worker, ticket) }
      }
    } onCancel: {
      exact_module_ModuleName_cancel(worker, ticket)
    }
  }

  private func open() -> UInt64 {
    let folder = URL.applicationSupportDirectory.appending(path: "modules/module-folder")
    let path = Data(folder.path(percentEncoded: false).utf8)
    let worker = path.withUnsafeBytes {
      exact_module_ModuleName_open($0.bindMemory(to: UInt8.self).baseAddress, $0.count)
    }
    self.worker = worker
    return worker
  }

  override func destroy() {
    if let worker { exact_module_ModuleName_close(worker) }
    // The library gives no provider this number, so it refuses a later call.
    worker = 0
    super.destroy()
  }
}

private final class RustReply: Sendable {
  let continuation: CheckedContinuation<Data, any Error>

  init(_ continuation: CheckedContinuation<Data, any Error>) {
    self.continuation = continuation
  }
}

private func answer(
  _ reply: UnsafeMutableRawPointer?, _ status: UInt32, _ bytes: UnsafePointer<UInt8>?,
  _ length: Int
) {
  guard let reply else { return }
  let data = bytes.map { Data(bytes: $0, count: length) } ?? Data()
  let result: Result<Data, any Error> =
    switch status {
    case 0: .success(data)
    case 2: .failure(ModuleCallError.busy(resource: "module-folder"))
    default:
      .failure(ModuleCallError.declaredRefusal(reason: String(decoding: data, as: UTF8.self)))
    }
  Unmanaged<RustReply>.fromOpaque(reply).takeRetainedValue().continuation.resume(with: result)
}

@MainActor
public func ModuleNameInvoke(
  _ instance: ExactModule, _ name: String, _ context: CallContext, _ bytes: Data,
  _ publish: @MainActor (Data) -> Bool = { _ in false }
) async throws -> Data {
  guard let provider = instance as? ModuleClass else {
    throw ModuleCallError.declaredRefusal(reason: "wrong provider")
  }
  return try await provider.run(name, context.requestId, bytes)
}
