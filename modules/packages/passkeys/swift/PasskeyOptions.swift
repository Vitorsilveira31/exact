import AuthenticationServices
import CryptoKit
import ExactModules
import Foundation

private func invalid(_ detail: String) -> ModuleCallError {
  .invalidArgument(field: "options", detail: detail)
}

/// Bytes as WebAuthn's JSON writes them, in base64url.
struct Base64URL: Decodable {
  let data: Data

  init(_ text: String) throws {
    var base64 = text.replacing("-", with: "+").replacing("_", with: "/")
    base64 += String(repeating: "=", count: (4 - base64.utf8.count % 4) % 4)
    guard !text.contains(where: "+/=".contains), let data = Data(base64Encoded: base64) else {
      throw invalid("A binary value is not base64url without padding.")
    }
    self.data = data
  }

  init(from decoder: any Decoder) throws {
    try self.init(decoder.singleValueContainer().decode(String.self))
  }
}

extension Data {
  var base64URL: String {
    base64EncodedString().replacing("+", with: "-").replacing("/", with: "_")
      .replacing("=", with: "")
  }
}

extension SymmetricKey {
  var base64URL: String { withUnsafeBytes { Data($0) }.base64URL }
}

struct Extensions: Decodable {
  struct Values: Decodable {
    let first: Base64URL
    let second: Base64URL?

    @available(iOS 18, macOS 15, *)
    var input: ASAuthorizationPublicKeyCredentialPRFAssertionInput.InputValues {
      .init(saltInput1: first.data, saltInput2: second?.data)
    }
  }
  struct PRF: Decodable {
    let eval: Values?
    let evalByCredential: [String: Values]?
  }
  let prf: PRF?
}

struct Descriptor: Decodable {
  let id: Base64URL
  var platform: ASAuthorizationPlatformPublicKeyCredentialDescriptor {
    .init(credentialID: id.data)
  }
}

private func decode<Options: Decodable>(_ json: String, _ name: String) throws -> Options {
  do {
    return try JSONDecoder().decode(Options.self, from: Data(json.utf8))
  } catch let error as ModuleCallError {
    throw error
  } catch {
    throw invalid("Pass the text of the server's \(name).")
  }
}

/// The app has no page whose address could stand in for a missing identifier.
private func provider(_ id: String?) throws -> ASAuthorizationPlatformPublicKeyCredentialProvider {
  guard let id, !id.isEmpty else {
    throw invalid("Name your domain in the options, as rp.id or rpId.")
  }
  return .init(relyingPartyIdentifier: id)
}

/// PublicKeyCredentialCreationOptionsJSON (WebAuthn 5.1.8).
struct CreationOptions: Decodable {
  struct Party: Decodable { let id: String? }
  struct User: Decodable {
    let id: Base64URL
    let name: String
    let displayName: String?
  }
  struct Algorithm: Decodable { let alg: Int }
  struct Selection: Decodable { let authenticatorAttachment, userVerification: String? }

  let rp: Party
  let user: User
  let challenge: Base64URL
  let pubKeyCredParams: [Algorithm]?
  let excludeCredentials: [Descriptor]?
  let authenticatorSelection: Selection?
  let attestation: String?
  let extensions: Extensions?

  init(json: String) throws {
    self = try decode(json, "PublicKeyCredentialCreationOptionsJSON")
  }

  /// None when this device's passkeys cannot satisfy the server: they use ES256 alone and are
  /// not security keys.
  func request() throws -> ASAuthorizationRequest? {
    let provider = try provider(rp.id)
    guard extensions?.prf?.evalByCredential == nil else {
      throw invalid("extensions.prf.evalByCredential belongs to a sign-in.")
    }
    let algorithms = pubKeyCredParams ?? []
    guard authenticatorSelection?.authenticatorAttachment != "cross-platform",
      algorithms.isEmpty || algorithms.contains(where: { $0.alg == -7 })
    else { return nil }
    let request = provider.createCredentialRegistrationRequest(
      challenge: challenge.data, name: user.name, userID: user.id.data)
    request.displayName = user.displayName
    if let kind = attestation { request.attestationPreference = .init(rawValue: kind) }
    if let check = authenticatorSelection?.userVerification {
      request.userVerificationPreference = .init(rawValue: check)
    }
    if #available(iOS 17.4, macOS 13.5, *) {
      request.excludedCredentials = (excludeCredentials ?? []).map(\.platform)
    }
    if #available(iOS 18, macOS 15, *), let prf = extensions?.prf {
      request.prf = prf.eval.map { .inputValues($0.input) } ?? .checkForSupport
    }
    return request
  }
}

/// PublicKeyCredentialRequestOptionsJSON (WebAuthn 5.1.9).
struct RequestOptions: Decodable {
  let rpId: String?
  let challenge: Base64URL
  let allowCredentials: [Descriptor]?
  let userVerification: String?
  let extensions: Extensions?

  init(json: String) throws {
    self = try decode(json, "PublicKeyCredentialRequestOptionsJSON")
  }

  func request() throws -> ASAuthorizationRequest {
    let request = try provider(rpId).createCredentialAssertionRequest(challenge: challenge.data)
    let allowed = allowCredentials ?? []
    request.allowedCredentials = allowed.map(\.platform)
    if let check = userVerification {
      request.userVerificationPreference = .init(rawValue: check)
    }
    guard let prf = extensions?.prf else { return request }
    let each = try Dictionary(
      (prf.evalByCredential ?? [:]).map { try (Base64URL($0).data, $1) }, uniquingKeysWith: { $1 })
    guard each.keys.allSatisfy({ id in allowed.contains { $0.id.data == id } }) else {
      throw invalid("evalByCredential names a credential that allowCredentials leaves out.")
    }
    if #available(iOS 18, macOS 15, *) {
      let each = each.mapValues(\.input)
      if let eval = prf.eval {
        request.prf = .inputValues(eval.input, perCredentialInputValues: each)
      } else if !each.isEmpty {
        request.prf = .perCredentialInputValues(each)
      }
    }
    return request
  }
}

/// The parts of a registration that WebAuthn's JSON repeats beside the attestation object.
struct AuthenticatorData {
  let raw: Data
  let algorithm: Int
  /// SubjectPublicKeyInfo, for the P-256 keys that Apple's passkeys have.
  let publicKey: Data?

  init(attestation: Data) throws {
    var reader = CBOR(attestation)
    guard let object = try reader.item() as? [AnyHashable: Any],
      let raw = object["authData"] as? Data
    else { throw CBOR.Malformed() }
    self.raw = raw
    // Hash 32, flags 1, counter 4 and AAGUID 16 bytes come before the credential's length.
    var data = CBOR(raw)
    _ = try data.take(53)
    let length = try data.take(2).reduce(0) { $0 << 8 | Int($1) }
    _ = try data.take(length)
    guard let key = try data.item() as? [AnyHashable: Any], let algorithm = key[3] as? Int else {
      throw CBOR.Malformed()
    }
    self.algorithm = algorithm
    if algorithm == -7, let x = key[-2] as? Data, let y = key[-3] as? Data {
      publicKey = try P256.Signing.PublicKey(rawRepresentation: x + y).derRepresentation
    } else {
      publicKey = nil
    }
  }
}

/// Reads CBOR (RFC 8949) of definite length. Each length is checked against what is left.
struct CBOR {
  struct Malformed: Error {}
  private var rest: Data

  init(_ data: Data) { rest = data }

  mutating func take(_ count: Int) throws -> Data {
    guard count <= rest.count else { throw Malformed() }
    defer { rest = rest.dropFirst(count) }
    return Data(rest.prefix(count))
  }

  mutating func item(depth: Int = 0) throws -> Any {
    guard depth < 8, let head = try take(1).first else { throw Malformed() }
    var number = Int(head & 31)
    if number >= 24 {
      guard number < 28 else { throw Malformed() }
      let bytes = try take(1 << (number - 24))
      // A length or key past Int's range cannot be right here.
      guard let wide = Int(exactly: bytes.reduce(UInt64(0)) { $0 << 8 | UInt64($1) }) else {
        throw Malformed()
      }
      number = wide
    }
    switch head >> 5 {
    case 0: return number
    case 1: return -1 - number
    case 2: return try take(number)
    case 3: return String(decoding: try take(number), as: UTF8.self)
    case 4:
      guard number <= rest.count else { throw Malformed() }
      return try (0..<number).map { _ in try item(depth: depth + 1) }
    case 5:
      guard number <= rest.count else { throw Malformed() }
      var map: [AnyHashable: Any] = [:]
      for _ in 0..<number {
        guard let key = try item(depth: depth + 1) as? AnyHashable else { throw Malformed() }
        map[key] = try item(depth: depth + 1)
      }
      return map
    case 6: return try item(depth: depth + 1)
    default: return number
    }
  }
}
