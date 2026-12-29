import ExactModules
import LocalAuthentication
import Security

/// Both calls refer to the worker that supplied the access control, even if a reload
/// replaces the worker while the prompt is on screen.
public typealias ExactSecretPrompt = (
  control: SecAccessControl, set: @MainActor (LAContext?) -> Bool
)

@MainActor
public protocol ExactSecretHost: AnyObject {
  func beginSecret(_ name: String) -> ExactSecretPrompt?
}

extension ExactModuleContext {
  public func beginSecret(_ name: String, for call: CallContext) throws
    -> ExactSecretPrompt
  {
    guard let host = try sdk(call, grant: "local-auth").anchor as? any ExactSecretHost,
      let prompt = host.beginSecret(name)
    else {
      throw ModuleCallError.invalidArgument(
        field: "secret", detail: "Name a protected secret.keep grant of this iOS app.")
    }
    return prompt
  }
}
