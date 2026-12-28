import ExactAppModules

import struct ExactModules.CallContext

final class ReaderModule: ExactModule {
  func normalize(context: CallContext, args: LocalReader_NormalizeArgs) async throws -> String {
    args.value.missingMethod()
  }
}
