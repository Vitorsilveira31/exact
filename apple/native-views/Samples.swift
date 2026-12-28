// A provider can end its stream with an error or without one. A module can declare a type with the
// name of either stream.
@MainActor
func exactSamples<Element: Sendable>(
  _ stream: _Concurrency.AsyncStream<Element>, _ receive: @MainActor (Element) async throws -> Void
) async throws {
  for await element in stream { try await receive(element) }
}

@MainActor
func exactSamples<Element: Sendable>(
  _ stream: _Concurrency.AsyncThrowingStream<Element, any Swift.Error>,
  _ receive: @MainActor (Element) async throws -> Void
) async throws {
  for try await element in stream { try await receive(element) }
}
