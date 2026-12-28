import ExactAppModules
import ExactModules

final class PulseModule: ExactModule {
  private let samples = AsyncStream<Double>.makeStream(bufferingPolicy: .bufferingNewest(1))

  func sampleBpm(context: CallContext, args: LocalPulse_SampleBpmArgs) async throws -> Double { 93 }

  func beginWorkout(context: CallContext, args: LocalPulse_BeginWorkoutArgs) async throws -> Bool {
    await Task.yield()
    samples.continuation.yield(107)
    return true
  }

  func readings(context: CallContext) -> AsyncStream<Double> {
    samples.continuation.yield(99)
    return samples.stream
  }

  override func destroy() { samples.continuation.finish() }
}
