import ExactAppModules
import ExactModules

extension ExactPasskeysModule {
  func isSupported(
    context call: CallContext, args: ExactPasskeys_IsSupportedArgs
  ) async throws -> Bool {
    Self.associated
  }
}
