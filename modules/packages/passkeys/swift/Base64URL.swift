import ExactModules
import Foundation

/// Bytes as WebAuthn's JSON writes them, in base64url.
struct Base64URL: Decodable {
  let data: Data

  init(_ text: String) throws {
    var base64 = text.replacing("-", with: "+").replacing("_", with: "/")
    base64 += String(repeating: "=", count: (4 - base64.utf8.count % 4) % 4)
    guard !text.contains(where: "+/=".contains), let data = Data(base64Encoded: base64) else {
      throw ModuleCallError.invalidArgument(
        field: "options", detail: "A binary value is not base64url without padding.")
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
