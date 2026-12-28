import ExactAppModules
import ExactModules
import LocalAuthentication

extension ExactPasskeysModule {
  func getClientCapabilities(
    context call: CallContext, args: ExactPasskeys_GetClientCapabilitiesArgs
  ) async throws -> PasskeyCapabilities {
    Self.capabilities(LAContext())
  }

  static func capabilities(_ context: LAContext) -> PasskeyCapabilities {
    defer { context.invalidate() }
    return PasskeyCapabilities(
      deviceSecure: context.canEvaluatePolicy(.deviceOwnerAuthentication, error: nil))
  }
}
