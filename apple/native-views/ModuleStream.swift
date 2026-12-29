private final class RustStream: @unchecked Sendable {
  let worker: RustWorker
  let ticket: UInt64
  let pointer: OpaquePointer
  private let lock = NSLock()
  private var stopping = false
  #if os(macOS)
    private var quitObserver: NSObjectProtocol?
  #endif

  init(
    _ worker: RustWorker, _ ticket: UInt64, _ name: String, _ fields: Data,
    _ capacity: UInt32, _ lossless: Bool
  ) {
    self.worker = worker
    self.ticket = ticket
    pointer = Data(name.utf8).withUnsafeBytes { operation in
      fields.withUnsafeBytes { arguments in
        exact_module_moduleName_start(
          worker.pointer, ticket, operation.bindMemory(to: UInt8.self).baseAddress,
          operation.count, arguments.bindMemory(to: UInt8.self).baseAddress,
          arguments.count, capacity, lossless)
      }
    }
  }

  func next() async throws -> Data? {
    try Task.checkCancellation()
    let value = try await withCheckedThrowingContinuation { continuation in
      let reply = Unmanaged.passRetained(RustReply(continuation)).toOpaque()
      exact_module_moduleName_next(pointer, reply, answer)
    }
    try Task.checkCancellation()
    return value.isEmpty ? nil : value
  }

  func stop() {
    lock.lock()
    defer { lock.unlock() }
    guard !stopping else { return }
    stopping = true
    // A hook may run arbitrary provider code. Keep the worker alive until it has run.
    #if os(macOS)
      let finished = DispatchGroup()
      finished.enter()
      quitObserver = NotificationCenter.default.addObserver(
        forName: Notification.Name("ExactMacClosingStreams"), object: nil, queue: nil
      ) { note in
        if let deadline = note.object as? DispatchTime { _ = finished.wait(timeout: deadline) }
      }
    #endif
    DispatchQueue.global().async { [self] in
      exact_module_moduleName_cancel(worker.pointer, ticket)
      exact_module_moduleName_stop(pointer)
      #if os(macOS)
        finished.leave()
        removeQuitObserver()
      #endif
    }
  }

  #if os(macOS)
    private func removeQuitObserver() {
      guard let quitObserver else { return }
      NotificationCenter.default.removeObserver(quitObserver)
      self.quitObserver = nil
    }
  #endif

  deinit {
    #if os(macOS)
      removeQuitObserver()
    #endif
    exact_module_moduleName_free(pointer)
  }
}

extension RustProvider {
  fileprivate func observe(
    _ name: String, _ ticket: UInt64, _ fields: Data, _ capacity: UInt32, _ lossless: Bool,
    _ publish: @MainActor (Data) -> Bool, _ latest: Bool
  ) async throws -> Data {
    let worker = self.worker ?? RustWorker()
    self.worker = worker
    let stream = RustStream(worker, ticket, name, fields, capacity, lossless)
    streams[ticket] = stream
    defer { streams.removeValue(forKey: ticket)?.stop() }
    return try await withTaskCancellationHandler(
      operation: {
        // latest samples
        var last: Data?
        while let sample = try await stream.next() {
          guard publish(sample) else { throw CancellationError() }
          last = sample
        }
        guard let last else { throw ModuleCallError.declaredRefusal(reason: "empty stream") }
        return last
      },
      onCancel: { stream.stop() },
      isolation: MainActor.shared)
  }
}
