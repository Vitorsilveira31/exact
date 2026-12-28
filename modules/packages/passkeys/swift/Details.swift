import AuthenticationServices
import ExactAppModules
import ExactModules
import Foundation

extension ExactPasskeysModule {
  func signalCurrentUserDetails(
    context call: CallContext, args: ExactPasskeys_SignalCurrentUserDetailsArgs
  ) async throws -> PasskeyUpdate {
    guard #available(iOS 26, macOS 26, *) else { return PasskeyUpdate(status: .unknown) }
    return await Self.update(args) { domain, handle, name in
      if #available(iOS 26.2, macOS 26.2, *) {
        try await ASCredentialDataManager().reportPublicKeyCredentialUpdate(
          relyingPartyIdentifier: domain, userHandle: handle, newName: name)
      } else {
        try await ASCredentialUpdater().reportPublicKeyCredentialUpdate(
          relyingPartyIdentifier: domain, userHandle: handle, newName: name)
      }
    }
  }

  static func update(
    _ args: ExactPasskeys_SignalCurrentUserDetailsArgs,
    report: (String, Data, String) async throws -> Void
  ) async -> PasskeyUpdate {
    guard args.displayName == nil else { return PasskeyUpdate(status: .unknown) }
    guard !args.rpId.allSatisfy(\.isWhitespace), let handle = try? Base64URL(args.userId).data,
      (1...64).contains(handle.count), handle.base64URL == args.userId
    else { return PasskeyUpdate(status: .refused) }
    do {
      try await report(args.rpId, handle, args.name)
      return PasskeyUpdate(status: .submitted)
    } catch {
      return PasskeyUpdate(status: .refused)
    }
  }
}
