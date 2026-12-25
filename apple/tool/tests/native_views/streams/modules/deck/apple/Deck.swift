import ExactAppModules

import struct ExactModules.CallContext
import enum ExactModules.ModuleCallError

/// A deck that counts how often an observation of each search starts and ends.
final class DeckModule: ExactModule {
  private struct Observer {
    let search: String
    let output: AsyncThrowingStream<DeckPage, any Error>.Continuation
  }
  private var rows = ["robin", "jay"]
  private var observers: [Int: Observer] = [:]
  private var calls = ["all": (starts: 0, ends: 0), "jay": (starts: 0, ends: 0)]
  private let seen = AsyncStream<String>.makeStream(bufferingPolicy: .bufferingNewest(1))

  func observations(context: CallContext) -> AsyncStream<String> { seen.stream }

  func observeDeck(context: CallContext, args: LocalDeck_ObserveDeckStreamInput)
    -> AsyncThrowingStream<DeckPage, any Error>
  {
    let id = Int(context.requestId)
    let search = args.search
    return AsyncThrowingStream(bufferingPolicy: .bufferingNewest(1)) { output in
      output.onTermination = { _ in
        Task { @MainActor [weak self] in self?.end(id, search) }
      }
      observers[id] = Observer(search: search, output: output)
      count(search) { $0.starts += 1 }
      show(id)
    }
  }

  func add(context: CallContext, args: LocalDeck_AddArgs) async throws {
    rows.append(args.row)
    for id in observers.keys { show(id) }
  }

  func stop(context: CallContext, args: LocalDeck_StopArgs) async throws {
    for observer in observers.values {
      observer.output.finish(throwing: ModuleCallError.busy(resource: "deck"))
    }
  }

  private func show(_ id: Int) {
    guard let observer = observers[id] else { return }
    let found = rows.filter { observer.search.isEmpty || $0 == observer.search }
    observer.output.yield(DeckPage(rows: found, count: Int64(found.count)))
  }

  private func end(_ id: Int, _ search: String) {
    observers[id] = nil
    count(search) { $0.ends += 1 }
  }

  private func count(_ search: String, _ change: (inout (starts: Int, ends: Int)) -> Void) {
    change(&calls[search.isEmpty ? "all" : search]!)
    let text = ["all", "jay"].map { "\($0) \(calls[$0]!.starts)/\(calls[$0]!.ends)" }
    seen.continuation.yield(text.joined(separator: " "))
  }
}
