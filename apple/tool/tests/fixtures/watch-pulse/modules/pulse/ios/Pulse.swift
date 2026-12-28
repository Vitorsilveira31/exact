import ExactAppModules
import ExactModules

final class PulseModule: ExactModule {
  func sampleBpm(context: CallContext, args: LocalPulse_SampleBpmArgs) async throws -> Double { 72 }
  func beginWorkout(context: CallContext, args: LocalPulse_BeginWorkoutArgs) async throws -> Bool {
    true
  }
  func readings(context: CallContext) -> AsyncStream<Double> {
    AsyncStream { $0.finish() }
  }
}
