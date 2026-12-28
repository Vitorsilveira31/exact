import ExactAppModules
import ExactModules

final class ProbeModule: ExactModule {
  func readID(context: CallContext, args: LocalProbe_ReadIDArgs) async throws -> Int64 {
    .max
  }

  func save(context: CallContext, args: LocalProbe_SaveArgs) async throws -> Reading {
    await Task.yield()
    return Reading(id: .min)
  }

  func readings(context: CallContext) -> AsyncStream<Reading> {
    AsyncStream {
      $0.yield(Reading(id: context.requestId == 3 ? .max : 93))
      $0.finish()
    }
  }

  func numbers(context: CallContext) -> AsyncStream<Int64> {
    AsyncStream {
      $0.yield(1)
      $0.yield(2)
      $0.finish()
    }
  }

  override func destroy() { print("destroy") }
}
