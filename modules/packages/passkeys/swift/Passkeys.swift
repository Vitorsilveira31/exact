import AuthenticationServices
import CryptoKit
import ExactAppModules
import ExactModules
import Foundation

extension ExactPasskeysModule {
  func create(
    context call: CallContext, args: ExactPasskeys_CreateArgs
  ) async throws -> PasskeyResult {
    let options = try CreationOptions(json: args.options)
    guard let request = try options.request(), Self.associated else {
      return PasskeyResult(status: .unsupported)
    }
    return try await perform(request, call, prf: options.extensions?.prf != nil)
  }

  func get(
    context call: CallContext, args: ExactPasskeys_GetArgs
  ) async throws -> PasskeyResult {
    let options = try RequestOptions(json: args.options)
    let request = try options.request()
    guard Self.associated else { return PasskeyResult(status: .unsupported) }
    let prf = options.extensions?.prf
    return try await perform(
      request, call, immediate: args.preferImmediatelyAvailableCredentials == true,
      prf: prf?.eval != nil || prf?.evalByCredential?.isEmpty == false)
  }

  private func perform(
    _ request: ASAuthorizationRequest, _ call: CallContext, immediate: Bool = false, prf: Bool
  ) async throws -> PasskeyResult {
    try await context.present(call) { presenter, reply in
      #if os(macOS)
        let window = presenter
      #else
        guard let window = presenter.viewIfLoaded?.window else {
          throw ModuleCallError.cancelled(requestId: call.requestId)
        }
      #endif
      let ceremony = Ceremony(request, in: window, prf: prf) { result in
        switch result {
        case .success(let answer): reply.send(answer)
        case .failure(let error): reply.fail(error)
        }
      }
      ceremony.start(immediate: immediate)
      return { ceremony.stop() }
    }
  }
}

/// One sheet of the system. The presentation keeps it alive until it answers or is retired.
@MainActor
final class Ceremony: NSObject, @MainActor ASAuthorizationControllerDelegate,
  @MainActor ASAuthorizationControllerPresentationContextProviding
{
  private let controller: ASAuthorizationController
  private let window: ASPresentationAnchor
  private let prf: Bool
  private let finish: (Result<PasskeyResult, any Error>) -> Void

  init(
    _ request: ASAuthorizationRequest, in window: ASPresentationAnchor, prf: Bool,
    finish: @escaping (Result<PasskeyResult, any Error>) -> Void
  ) {
    controller = ASAuthorizationController(authorizationRequests: [request])
    self.window = window
    self.prf = prf
    self.finish = finish
    super.init()
    controller.delegate = self
    controller.presentationContextProvider = self
  }

  func start(immediate: Bool = false) {
    if !immediate {
      controller.performRequests()
    } else if !performImmediately(controller) {
      finish(.success(PasskeyResult(status: .unsupported)))
    }
  }
  func stop() { controller.cancel() }

  func presentationAnchor(for controller: ASAuthorizationController) -> ASPresentationAnchor {
    window
  }

  func authorizationController(
    controller: ASAuthorizationController,
    didCompleteWithAuthorization authorization: ASAuthorization
  ) {
    finish(
      Result {
        switch authorization.credential {
        case let made as ASAuthorizationPlatformPublicKeyCredentialRegistration:
          try PasskeyResult(made, prf: prf)
        case let signed as ASAuthorizationPlatformPublicKeyCredentialAssertion:
          try PasskeyResult(signed, prf: prf)
        default: throw ASAuthorizationError(.invalidResponse)
        }
      })
  }

  func authorizationController(
    controller: ASAuthorizationController, didCompleteWithError error: any Error
  ) {
    finish(.success(PasskeyResult(error)))
  }
}

@available(iOS 16.6, *)
extension ASAuthorizationPublicKeyCredentialAttachment {
  fileprivate var name: String { self == .platform ? "platform" : "cross-platform" }
}

extension PasskeyResult {
  init(status: PasskeyStatus) {
    self.init(status: status, credential: nil, prf: nil, message: nil)
  }

  init(_ error: any Error) {
    guard let code = (error as? ASAuthorizationError)?.errorCode else {
      self.init(status: .unknown)
      return
    }
    let status: PasskeyStatus
    switch code {
    case ASAuthorizationError.canceled.rawValue: status = .cancelled
    case ASAuthorizationError.failed.rawValue: status = .refused
    // matchedExcludedCredential and deviceNotConfiguredForPasskeyCreation are newer than the minimum OS.
    case 1006: status = .exists
    case 1010: status = .unsupported
    default: status = .unknown
    }
    self.init(
      status: status, credential: nil, prf: nil, message: nil,
      failure: PasskeyFailure(code: String(code)))
  }

  init(_ made: ASAuthorizationPlatformPublicKeyCredentialRegistration, prf asked: Bool) throws {
    guard let object = made.rawAttestationObject else { throw CBOR.Malformed() }
    let data = try AuthenticatorData(attestation: object)
    var attachment: String?
    if #available(iOS 16.6, *) { attachment = made.attachment.name }
    var response: [String: Any] = [
      "clientDataJSON": made.rawClientDataJSON.base64URL,
      "attestationObject": object.base64URL,
      "authenticatorData": data.raw.base64URL,
      "publicKeyAlgorithm": data.algorithm,
      "transports": attachment == "cross-platform" ? ["hybrid"] : ["hybrid", "internal"],
    ]
    response["publicKey"] = data.publicKey?.base64URL
    var prf: PasskeyPrf?
    if asked {
      prf = PasskeyPrf(enabled: false, first: nil, second: nil)
      if #available(iOS 18, macOS 15, *), let made = made.prf {
        prf = PasskeyPrf(
          enabled: made.isSupported, first: made.first?.base64URL, second: made.second?.base64URL)
      }
    }
    try self.init(
      id: made.credentialID, attachment: attachment, response: response, prf: prf,
      extensions: prf.map { ["prf": ["enabled": $0.enabled]] } ?? [:])
  }

  init(_ signed: ASAuthorizationPlatformPublicKeyCredentialAssertion, prf asked: Bool) throws {
    var response = [
      "clientDataJSON": signed.rawClientDataJSON.base64URL,
      "authenticatorData": signed.rawAuthenticatorData.base64URL,
      "signature": signed.signature.base64URL,
    ]
    if !signed.userID.isEmpty { response["userHandle"] = signed.userID.base64URL }
    var prf: PasskeyPrf?
    if asked {
      prf = PasskeyPrf(enabled: false, first: nil, second: nil)
      if #available(iOS 18, macOS 15, *), let signed = signed.prf {
        prf = PasskeyPrf(
          enabled: true, first: signed.first.base64URL, second: signed.second?.base64URL)
      }
    }
    var attachment: String?
    if #available(iOS 16.6, *) { attachment = signed.attachment.name }
    // WebAuthn reports `enabled` only when a passkey is made.
    try self.init(
      id: signed.credentialID, attachment: attachment, response: response, prf: prf,
      extensions: asked ? ["prf": [String: Any]()] : [:])
  }

  /// The JSON goes to the server, so it leaves out what the passkey derived (WebAuthn 10.1.4).
  private init(
    id: Data, attachment: String?, response: [String: Any], prf: PasskeyPrf?,
    extensions: [String: Any]
  ) throws {
    var json: [String: Any] = [
      "id": id.base64URL, "rawId": id.base64URL, "type": "public-key",
      "response": response, "clientExtensionResults": extensions,
    ]
    json["authenticatorAttachment"] = attachment
    let text = try JSONSerialization.data(withJSONObject: json, options: .sortedKeys)
    self.init(
      status: .completed, credential: String(decoding: text, as: UTF8.self), prf: prf,
      message: nil)
  }
}
