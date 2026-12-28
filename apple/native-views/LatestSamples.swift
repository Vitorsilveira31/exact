import ExactAppModules
import Foundation

import enum ExactModules.ModuleCallError

@MainActor
final class ExactLatestSamples<Element: Sendable> {
  // Queue only a wake so offers can replace the pending sample until the
  // consumer takes it, even if the previous encode spans several frames.
  private let ready = _Concurrency.AsyncStream<Void>.makeStream(
    bufferingPolicy: .bufferingNewest(1))
  private let context: ExactModuleContext
  private(set) var frame: ExactTicket?
  private var late: ExactTicket?
  private var pending: Element?
  private var finished = false
  private var failure: (any Swift.Error)?

  init(_ context: ExactModuleContext) {
    self.context = context
  }

  func offer(_ element: Element) {
    guard !finished else { return }
    if pending == nil {
      frame = context.frames { [weak self] _ in self?.flush() }
      // A hidden or covered window, or an app in the background, has no display frames.
      late = context.after(100) { [weak self] in self?.flush() }
    }
    pending = .some(element)
  }

  func flush() {
    guard let frame else { return }
    frame.stop()
    late?.stop()
    (self.frame, late) = (nil, nil)
    ready.continuation.yield(())
  }

  func finish(flushing: Bool, _ error: (any Swift.Error)? = nil) {
    if !flushing { pending = nil }
    guard !finished else { return }
    finished = true
    failure = error
    flush()
    ready.continuation.finish()
  }

  // An actor hop keeps the request's cancellation state throughout the encode.
  private actor Encoder {
    func encode(_ value: Element, using body: @Sendable (Element) throws -> Data)
      -> Swift.Result<Data, Swift.Error>
    {
      Swift.Result {
        try Swift.Task.checkCancellation()
        return try body(value)
      }
    }
  }

  func deliver(
    _ publish: @MainActor (Data) async -> Bool, encode: @Sendable (Element) throws -> Data
  )
    async throws -> Data
  {
    defer { finish(flushing: false) }
    let encoder = Encoder()
    var last: Data?
    for await _ in ready.stream {
      guard let value = pending else { break }
      pending = nil
      let result = await encoder.encode(value, using: encode)
      try Swift.Task.checkCancellation()
      let sample = try result.get()
      // A newer frame or final flush can replace a sample, never a refusal.
      if pending != nil && frame == nil { continue }
      guard await publish(sample) else { throw CancellationError() }
      last = sample
    }
    try Swift.Task.checkCancellation()
    if let failure { throw failure }
    guard let last else { throw ModuleCallError.declaredRefusal(reason: "empty stream") }
    return last
  }

  func observe(
    _ input: _Concurrency.AsyncStream<Element>, _ publish: @MainActor (Data) async -> Bool,
    encode: @Sendable (Element) throws -> Data
  ) async throws -> Data {
    try await observe(publish, encode: encode) { try await exactSamples(input, $0) }
  }

  func observe(
    _ input: _Concurrency.AsyncThrowingStream<Element, any Swift.Error>,
    _ publish: @MainActor (Data) async -> Bool, encode: @Sendable (Element) throws -> Data
  ) async throws -> Data {
    try await observe(publish, encode: encode) { try await exactSamples(input, $0) }
  }

  private func observe(
    _ publish: @MainActor (Data) async -> Bool, encode: @Sendable (Element) throws -> Data,
    read:
      @escaping @MainActor @Sendable (@MainActor (Element) async throws -> Void) async throws ->
      Void
  ) async throws -> Data {
    // An unfolding stream can stay suspended after cancellation. Retire the
    // request without waiting for the provider or keeping its context alive.
    let producer = Swift.Task { @MainActor [weak self] in
      var failure: (any Swift.Error)?
      do {
        try await read { element in
          try Swift.Task.checkCancellation()
          self?.offer(element)
        }
      } catch { failure = error }
      // The last value comes before the error that ends the stream.
      self?.finish(flushing: !Swift.Task.isCancelled, failure)
    }
    defer { producer.cancel() }
    // Swift 6.4 can abort in the implicit overload when the host and SDK
    // link copies built at different optimization levels.
    return try await Swift.withTaskCancellationHandler(
      operation: { try await deliver(publish, encode: encode) },
      onCancel: { producer.cancel() },
      isolation: Swift.MainActor.shared)
  }
}
