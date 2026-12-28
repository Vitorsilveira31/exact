import AuthenticationServices
import CryptoKit
import ExactAppModules
import ExactModules
import LocalAuthentication

// Stand in for the person and the system's sheet. The requests are the system's own.
@MainActor protocol ASAuthorizationControllerDelegate: AnyObject {
  func authorizationController(
    controller: ASAuthorizationController, didCompleteWithAuthorization: ASAuthorization)
  func authorizationController(
    controller: ASAuthorizationController, didCompleteWithError: any Error)
}
@MainActor protocol ASAuthorizationControllerPresentationContextProviding: AnyObject {}

struct ASAuthorization { let credential: Any }

@MainActor final class ASAuthorizationController {
  static var open: [ASAuthorizationController] = []
  weak var delegate: (any ASAuthorizationControllerDelegate)?
  weak var presentationContextProvider: (any ASAuthorizationControllerPresentationContextProviding)?

  init(authorizationRequests: [ASAuthorizationRequest]) {}
  var immediate = false
  func performRequests() { Self.open.append(self) }
  func performRequests(options: AuthenticationServices.ASAuthorizationController.RequestOptions) {
    immediate = options == .preferImmediatelyAvailableCredentials
    Self.open.append(self)
  }
  func cancel() { Self.open.removeAll { $0 === self } }
}

struct ASAuthorizationPlatformPublicKeyCredentialRegistration {
  var credentialID = Vectors.id
  var rawAttestationObject: Data? = Vectors.attestation
  var rawClientDataJSON = Vectors.registered
  var attachment = ASAuthorizationPublicKeyCredentialAttachment.platform
  var output: Any?
  @available(macOS 15, *)
  var prf: ASAuthorizationPublicKeyCredentialPRFRegistrationOutput? {
    output as? ASAuthorizationPublicKeyCredentialPRFRegistrationOutput
  }
}

struct ASAuthorizationPlatformPublicKeyCredentialAssertion {
  var credentialID = Vectors.id
  var rawClientDataJSON = Vectors.asserted
  var rawAuthenticatorData = Vectors.authenticator
  var signature = Vectors.signature
  var userID = Data([1, 2, 3])
  var attachment = ASAuthorizationPublicKeyCredentialAttachment.crossPlatform
  var output: Any?
  @available(macOS 15, *)
  var prf: ASAuthorizationPublicKeyCredentialPRFAssertionOutput? {
    output as? ASAuthorizationPublicKeyCredentialPRFAssertionOutput
  }
}

extension Data {
  init(hex: String) {
    var rest = Substring(hex)
    self.init()
    while let byte = UInt8(rest.prefix(2), radix: 16) {
      append(byte)
      rest = rest.dropFirst(2)
    }
  }
}

/// WebAuthn Level 3, 16.2 (ES256 with no attestation) and 16.17.1.1 (prf).
enum Vectors {
  static let challenge = Data(
    hex: "00c30fb78531c464d2b6771dab8d7b603c01162f2fa486bea70f283ae556e130")
  static let id = Data(hex: "f91f391db4c9b2fde0ea70189cba3fb63f579ba6122b33ad94ff3ec330084be4")
  static let x = Data(hex: "afefa16f97ca9b2d23eb86ccb64098d20db90856062eb249c33a9b672f26df61")
  static let y = Data(hex: "930a56b87a2fca66334b03458abf879717c12cc68ed73290af2e2664796b9220")
  static let made =
    Data(
      hex: "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b559000000008446ccb9ab1d"
        + "b374750b2367ff6f3a1f0020") + id + Data(hex: "a5010203262001215820") + x
    + Data(hex: "225820") + y
  static let attestation =
    Data(hex: "a363666d74646e6f6e656761747453746d74a068617574684461746158a4") + made
  static let authenticator = Data(
    hex: "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b51900000000")
  static let signature = Data(
    hex: "3046022100f50a4e2e4409249c4a853ba361282f09841df4dd4547a13a87780218deffcd380221008480ac0f"
      + "0b93538174f575bf11a1dd5d78c6e486013f937295ea13653e331e87")
  static let asserted = Data(
    #"{"type":"webauthn.get","challenge":"OcDnUhQXulTUPo3JUXT0I97pvzzYBP9tZchXyav01Ag","origin":"https://example.org","crossOrigin":false}"#
      .utf8)
  static let registered = Data(
    #"{"type":"webauthn.create","challenge":"AMMPt4UxxGTStncdq417YDwBFi8vpIa-pw8oOuVW4TA","origin":"https://example.org","crossOrigin":false}"#
      .utf8)
  static let derived = Data(hex: "c4172e982e9097c39a6c0cb720cb375b92e3fcad154a63e43a93f1096b1e1973")
  static let other = "e02eZ9lPp0UdkF4vGRO4-NxlhWBkL1FCmsmb1tTfRyE"
}

func check(_ holds: Bool, _ claim: String = "a wrong answer", line: Int = #line) {
  if !holds { fatalError("\(claim) at line \(line)") }
}

final class LAContext {
  let secure: Bool
  var invalidated = false
  init(secure: Bool = true) { self.secure = secure }
  func invalidate() { invalidated = true }
  func canEvaluatePolicy(_ policy: LAPolicy, error: NSErrorPointer) -> Bool {
    precondition(policy == .deviceOwnerAuthentication)
    return secure
  }
}

@main struct Main {
  static func main() async throws {
    for secure in [false, true] {
      let context = LAContext(secure: secure)
      let answer = ExactPasskeysModule.capabilities(context)
      precondition(context.invalidated)
      precondition(answer == PasskeyCapabilities(deviceSecure: secure))
    }
    let args = ExactPasskeys_SignalCurrentUserDetailsArgs(
      displayName: nil, name: "new-login", rpId: "example.org", userId: "AQID")
    let sent = await ExactPasskeysModule.update(args) { domain, handle, login in
      check(domain == "example.org" && handle == Data([1, 2, 3]) && login == "new-login")
    }
    check(sent.status == .submitted)
    let refused = await ExactPasskeysModule.update(args) { _, _, _ in
      throw ASAuthorizationError(.failed)
    }
    check(refused.status == .refused)
    let nowhere = ExactPasskeys_SignalCurrentUserDetailsArgs(
      displayName: nil, name: "new-login", rpId: " ", userId: "AQID")
    let blank = await ExactPasskeysModule.update(nowhere) { _, _, _ in fatalError("blank domain") }
    check(blank.status == .refused)
    let both = ExactPasskeys_SignalCurrentUserDetailsArgs(
      displayName: "New name", name: "new-login", rpId: "example.org", userId: "AQID")
    let unsupported = await ExactPasskeysModule.update(both) { _, _, _ in
      fatalError("lost displayName")
    }
    check(unsupported.status == .unknown)
    if #available(macOS 15, *) { try await Ceremonies.run() }
  }
}

@available(macOS 15, *)
enum Ceremonies {
  @MainActor static func run() async throws {
    try registrationOptions()
    try signInOptions()
    try registrations()
    try signIns()
    try endings()
    try cbor()
    try await unsigned()
  }

  static func json(_ result: PasskeyResult) throws -> NSDictionary {
    try JSONSerialization.jsonObject(with: Data(result.credential!.utf8)) as! NSDictionary
  }

  static func refuses(_ part: String, _ body: () throws -> Void) {
    do {
      try body()
      fatalError("accepted \(part)")
    } catch ModuleCallError.invalidArgument("options", let detail) {
      check(detail.contains(part), detail)
    } catch { fatalError("\(error)") }
  }

  /// `more` adds members to the smallest options a server sends.
  static func creation(_ more: String = "", rp: String = #"{"id":"example.org","name":"Example"}"#)
    throws -> ASAuthorizationPlatformPublicKeyCredentialRegistrationRequest?
  {
    try CreationOptions(
      json: """
        {"rp":\(rp),"user":{"id":"AQID","name":"kay","displayName":"Kay"},
         "challenge":"\(Vectors.challenge.base64URL)","hints":["client-device"]\(more)}
        """
    ).request() as! ASAuthorizationPlatformPublicKeyCredentialRegistrationRequest?
  }

  static func registrationOptions() throws {
    let request = try creation(
      """
      ,"pubKeyCredParams":[{"type":"public-key","alg":-8},{"type":"public-key","alg":-7}],
      "excludeCredentials":[{"type":"public-key","id":"\(Vectors.id.base64URL)","transports":["usb"]}],
      "authenticatorSelection":{"residentKey":"required","userVerification":"required"},
      "attestation":"direct",
      "extensions":{"credProps":true,"prf":{"eval":{"first":"AQIDBA","second":"BQYHCA"}}}
      """)!
    check(request.relyingPartyIdentifier == "example.org")
    check(request.challenge == Vectors.challenge && request.userID == Data([1, 2, 3]))
    check(request.name == "kay" && request.displayName == "Kay")
    check(request.userVerificationPreference == .required)
    check(request.attestationPreference == .direct)
    check(request.excludedCredentials!.map(\.credentialID) == [Vectors.id])
    let values = request.prf!.inputValues!
    check(values.saltInput1 == Data([1, 2, 3, 4]))
    check(values.saltInput2 == Data([5, 6, 7, 8]))
    // Asking whether the passkey can derive values needs no input.
    check(try creation(#","extensions":{"prf":{}}"#)!.prf!.shouldCheckForSupport)
    check(try creation()!.prf == nil)

    // Nothing here would satisfy the server, so no sheet opens.
    check(
      try creation(#","authenticatorSelection":{"authenticatorAttachment":"cross-platform"}"#)
        == nil)
    check(try creation(#","pubKeyCredParams":[{"type":"public-key","alg":-257}]"#) == nil)

    refuses("rp.id") { _ = try creation(rp: #"{"name":"Example"}"#) }
    refuses("evalByCredential") {
      _ = try creation(#","extensions":{"prf":{"evalByCredential":{"AQID":{"first":"AQ"}}}}"#)
    }
    refuses("PublicKeyCredentialCreationOptionsJSON") { _ = try CreationOptions(json: "{}") }
    refuses("base64url") {
      _ = try creation(#","excludeCredentials":[{"type":"public-key","id":"a+b/"}]"#)
    }
  }

  static func signIn(_ more: String = "") throws
    -> ASAuthorizationPlatformPublicKeyCredentialAssertionRequest
  {
    try RequestOptions(
      json: #"{"rpId":"example.org","challenge":"\#(Vectors.challenge.base64URL)"\#(more)}"#
    ).request() as! ASAuthorizationPlatformPublicKeyCredentialAssertionRequest
  }

  static func signInOptions() throws {
    let plain = try signIn()
    check(plain.relyingPartyIdentifier == "example.org" && plain.prf == nil)
    check(plain.challenge == Vectors.challenge && plain.allowedCredentials.isEmpty)
    let allowed =
      #","userVerification":"discouraged","allowCredentials":[{"type":"public-key","id":"\#(Vectors.other)"}]"#
    let each = #""evalByCredential":{"\#(Vectors.other)":{"first":"CQoLDA"}}"#
    let both = try signIn(
      allowed + #","extensions":{"prf":{"eval":{"first":"AQIDBA"},\#(each)}}"#)
    check(both.userVerificationPreference == .discouraged)
    let id = try Base64URL(Vectors.other).data
    check(both.allowedCredentials.map(\.credentialID) == [id])
    check(both.prf!.inputValues!.saltInput1 == Data([1, 2, 3, 4]))
    check(
      both.prf!.perCredentialInputValues![id]!.saltInput1 == Data([9, 10, 11, 12]))
    let only = try signIn(allowed + #","extensions":{"prf":{\#(each)}}"#).prf!
    check(only.inputValues == nil && only.perCredentialInputValues!.count == 1)
    refuses("evalByCredential") { _ = try signIn(#","extensions":{"prf":{\#(each)}}"#) }
    refuses("rpId") { _ = try RequestOptions(json: #"{"challenge":"AQ"}"#).request() }
  }

  @MainActor static func answer(
    prf: Bool, _ reply: (ASAuthorizationController) -> Void
  ) throws -> PasskeyResult {
    var results: [Result<PasskeyResult, any Error>] = []
    let ceremony = try Ceremony(signIn(), in: NSWindow(), prf: prf) { results.append($0) }
    ceremony.start()
    reply(ASAuthorizationController.open.removeLast())
    check(results.count == 1)
    return try results[0].get()
  }

  @MainActor static func complete(_ credential: Any, prf: Bool = false) throws -> PasskeyResult {
    try answer(prf: prf) {
      $0.delegate!.authorizationController(
        controller: $0, didCompleteWithAuthorization: ASAuthorization(credential: credential))
    }
  }

  @MainActor static func registrations() throws {
    typealias Made = ASAuthorizationPlatformPublicKeyCredentialRegistration
    let key = try P256.Signing.PublicKey(rawRepresentation: Vectors.x + Vectors.y)
    let expected: NSDictionary = [
      "id": Vectors.id.base64URL, "rawId": Vectors.id.base64URL, "type": "public-key",
      "authenticatorAttachment": "platform",
      "clientExtensionResults": [String: Any](),
      "response": [
        "clientDataJSON": Vectors.registered.base64URL,
        "attestationObject": Vectors.attestation.base64URL,
        "authenticatorData": Vectors.made.base64URL,
        "publicKey": key.derRepresentation.base64URL,
        "publicKeyAlgorithm": -7, "transports": ["hybrid", "internal"],
      ] as [String: Any],
    ]
    let plain = try complete(Made())
    check(plain.status == .completed && plain.prf == nil && plain.message == nil)
    check(try json(plain) == expected)

    let secret = SymmetricKey(data: Vectors.derived)
    let derived = try complete(
      Made(
        output: ASAuthorizationPublicKeyCredentialPRFRegistrationOutput(
          first: secret, second: secret)), prf: true)
    check(derived.prf!.enabled)
    check(derived.prf!.first == Vectors.derived.base64URL)
    check(derived.prf!.second == Vectors.derived.base64URL)
    check(!derived.credential!.contains(Vectors.derived.base64URL), "the server got a secret")
    check(
      try json(derived)["clientExtensionResults"] as! NSDictionary == ["prf": ["enabled": true]])

    for (output, enabled) in [(.supported, true), (.unsupported, false), (nil, false)]
      as [(ASAuthorizationPublicKeyCredentialPRFRegistrationOutput?, Bool)]
    {
      let result = try complete(Made(output: output), prf: true)
      check(result.prf!.enabled == enabled && result.prf!.first == nil)
      check(
        try json(result)["clientExtensionResults"] as! NSDictionary
          == ["prf": ["enabled": enabled]])
    }
  }

  @MainActor static func signIns() throws {
    typealias Signed = ASAuthorizationPlatformPublicKeyCredentialAssertion
    let expected: NSDictionary = [
      "id": Vectors.id.base64URL, "rawId": Vectors.id.base64URL, "type": "public-key",
      "authenticatorAttachment": "cross-platform",
      "clientExtensionResults": [String: Any](),
      "response": [
        "clientDataJSON": Vectors.asserted.base64URL,
        "authenticatorData": Vectors.authenticator.base64URL,
        "signature": Vectors.signature.base64URL, "userHandle": "AQID",
      ],
    ]
    check(try json(complete(Signed())) == expected)
    let anonymous = try json(complete(Signed(userID: Data())))["response"] as! NSDictionary
    check(anonymous["userHandle"] == nil)

    let output = ASAuthorizationPublicKeyCredentialPRFAssertionOutput(
      first: SymmetricKey(data: Vectors.derived), second: nil)
    let derived = try complete(Signed(output: output), prf: true)
    check(derived.prf!.enabled && derived.prf!.second == nil)
    check(derived.prf!.first == Vectors.derived.base64URL)
    check(!derived.credential!.contains(Vectors.derived.base64URL), "the server got a secret")
    let without = try complete(Signed(), prf: true)
    check(without.prf?.enabled == false && without.prf?.first == nil)
  }

  @MainActor static func endings() throws {
    func fail(_ code: Int) throws -> PasskeyResult {
      try answer(prf: false) {
        $0.delegate!.authorizationController(
          controller: $0,
          didCompleteWithError: NSError(
            domain: ASAuthorizationError.errorDomain, code: code,
            userInfo: [NSLocalizedDescriptionKey: "Not associated with domain example.org"]))
      }
    }
    for (code, status) in [
      (1001, .cancelled), (1006, .exists), (1010, .unsupported), (1004, .refused), (1000, .unknown),
      (1005, .unknown),
    ]
      as [(Int, PasskeyStatus)]
    {
      let result = try fail(code)
      check(result.status == status && result.credential == nil && result.message == nil)
      check(result.failure?.code == String(code) && result.prf == nil)
    }
    let foreign = PasskeyResult(NSError(domain: "private", code: 1001))
    check(foreign.status == .unknown && foreign.failure == nil)

    let left = try Ceremony(signIn(), in: NSWindow(), prf: false) { _ in }
    left.start()
    check(!ASAuthorizationController.open.last!.immediate)
    left.stop()
    left.start(immediate: true)
    check(ASAuthorizationController.open.last!.immediate)
    left.stop()
    check(ASAuthorizationController.open.isEmpty, "a retired call kept its sheet")
  }

  static func cbor() throws {
    func read(_ hex: String) throws -> Any {
      var reader = CBOR(Data(hex: hex))
      return try reader.item()
    }
    check(try read("390100") as! Int == -257 && read("27") as! Int == -8)
    check(try read("c11a514b67b0") as! Int == 1_363_896_240)
    check(try read("1b7fffffffffffffff") as! Int == .max)
    check(try read("3b7fffffffffffffff") as! Int == .min)
    for wrong in [
      "", "1bffffffffffffffff", "5affffffff00", "9b7fffffffffffffff", "ba7fffffff", "5f41ff",
      "a1a000",
      String(repeating: "81", count: 100) + "00",
    ] {
      do {
        _ = try read(wrong)
        fatalError("read \(wrong)")
      } catch is CBOR.Malformed {}
    }
    for size in [0, 30, Vectors.attestation.count - 1] {
      do {
        _ = try AuthenticatorData(attestation: Vectors.attestation.prefix(size))
        fatalError("read a cut attestation object")
      } catch is CBOR.Malformed {}
    }
  }

  /// This program's signature names no domain.
  @MainActor static func unsigned() async throws {
    let module = ExactPasskeysModule(context: ExactModuleContext())
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .userGesture,
      userActivation: true, foreground: true)
    let supported = try await module.isSupported(context: call, args: .init())
    check(!supported)
    let options = #"{"rpId":"example.org","challenge":"AQID"}"#
    let result = try await module.get(context: call, args: .init(options: options))
    check(result.status == .unsupported)
    // Wrong options fail also where nothing could be signed.
    let nameless = #"{"challenge":"AQID"}"#
    let refused = try? await module.get(context: call, args: .init(options: nameless))
    check(refused == nil)
  }
}
