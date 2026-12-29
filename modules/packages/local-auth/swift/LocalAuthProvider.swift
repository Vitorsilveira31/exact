import ExactAppModules
import ExactModules

/// Answers an app's calls from one session.
final class ExactLocalAuthModule: ExactModule {
  private let session = ExactLocalAuthSession()

  #if os(iOS)
    private var waiting: [String: @MainActor () -> Void] = [:]
  #endif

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
      var access: ExactSecretPrompt?
      let prompt = args.secret.map { name in
        ExactLocalAuthSession.Prompt { [self] in
          let request = try context.beginSecret(name, for: call)
          waiting.removeValue(forKey: name)?()
          access = request
          return request.control
        }
      }
      var delivered = false
      defer { if !delivered { prompt?.context.invalidate() } }
      let result: LocalAuthResult = try await context.present(call) { [session] _, reply in
        let task = Task {
          do {
            reply.send(try await session.authenticate(context: call, args: args, prompt: prompt))
          } catch {
            reply.fail(error)
          }
        }
        return { task.cancel() }
      }
      // present checks that the requesting screen still owns the answer.
      if let name = args.secret, let access, let prompt, result.status == .authenticated {
        guard access.set(prompt.context) else {
          return LocalAuthResult(status: .failed)
        }
        delivered = true
        let expiry = Task { [weak self] in
          try await Task.sleep(for: .seconds(10))
          guard !Task.isCancelled else { return }
          self?.waiting.removeValue(forKey: name)?()
        }
        waiting[name] = {
          expiry.cancel()
          _ = access.set(nil)
        }
      }
      return result
    #endif
  }

  override func destroy() {
    session.close()
    #if os(iOS)
      for end in waiting.values { end() }
      waiting.removeAll()
    #endif
  }
}
