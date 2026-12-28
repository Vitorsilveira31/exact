import ExactAppModules
import ExactModules

final class ReaderModule: ExactModule {
  func measure(context call: CallContext, args: LocalReader_MeasureArgs) async throws -> String {
    "\(try await context.readFile(args.path, for: call).count) bytes"
  }
}
