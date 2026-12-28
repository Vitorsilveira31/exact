import ExactAppModules
import ExactModules

/// Answers an app's calls from one session.
final class ExactLocalAuthModule: ExactModule {
  private let session = ExactLocalAuthSession()

  func canAuthenticate(
    context call: CallContext, args: ExactLocalAuth_CanAuthenticateArgs
  ) async throws -> LocalAuthCapabilities {
    try await session.canAuthenticate(context: call, args: args)
  }

  func authenticate(
    context call: CallContext, args: ExactLocalAuth_AuthenticateArgs
  ) async throws -> LocalAuthResult {
    #if os(macOS)
      // The system's panel belongs to no window, and a window with a sheet open could not present.
      return try await session.authenticate(context: call, args: args)
    #else
      return try await context.present(call) { [session] _, reply in
        let prompt = Task {
          do {
            reply.send(try await session.authenticate(context: call, args: args))
          } catch {
            reply.fail(error)
          }
        }
        return { prompt.cancel() }
      }
    #endif
  }

  override func destroy() { session.close() }
}
