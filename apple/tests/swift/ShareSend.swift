import CryptoKit
import Foundation

typealias ShareAnswer = (status: UInt16, body: Data)
let shareLimit = 64 << 10

struct ShareDeadline {
  func budget() -> UInt32? { 1000 }
}

let info: [String: Any] = [
  "ExactShareOrigins": [
    "https://league.example:443", "http://localhost:8080", "https://scores.example:443",
    "https://other.example:443",
  ],
  "ExactShareSecrets": ["session", "empty", "split", "absent", "auth.access_token"],
  "ExactShareSession": ["auth.access_token", "auth.slot.0123456789abcdef."],
  "ExactShareSecretService": "com.example.app/exact.secrets",
]

func value(_ key: String) -> Any? { info[key] }

/// The records of Exact's sign-in, which each check sets.
nonisolated(unsafe) var records: [String: String] = [:]
/// What the app writes after the extension has read a token slot.
nonisolated(unsafe) var meanwhile: [String: String?] = [:]
nonisolated(unsafe) var loginReads = 0

func keychain(_ query: [CFString: Any], _ found: inout CFTypeRef?) -> OSStatus {
  let kept =
    switch query[kSecAttrService] as? String {
    case "com.example.app/exact.secrets":
      ["session": "s3cret", "empty": "", "split": "a\r\nx: y", "undeclared": "other"]
    case "com.example.app/exact.secrets/credentials": records
    default: fatalError("another service")
    }
  if (query[kSecAttrService] as? String)?.hasSuffix("/credentials") == true { loginReads += 1 }
  let name = query[kSecAttrAccount] as? String ?? ""
  if name.hasPrefix("auth.slot.") { for (name, text) in meanwhile { records[name] = text } }
  guard let text = kept[name] else {
    return errSecItemNotFound
  }
  found = Data(text.utf8) as CFData
  return errSecSuccess
}

@main
class Controller {
  static func main() {
    func read(_ lines: String...) -> URLRequest? {
      request(Data(lines.joined(separator: "\n").utf8))
    }
    let sent = read(
      "https://league.example/scores?week=1", "authorization", "Bearer {secret:session}", "x-two",
      "{secret:session}-{secret:session}", "", "one\n\ntwo")
    precondition(sent?.httpMethod == "POST")
    precondition(sent?.url?.absoluteString == "https://league.example/scores?week=1")
    precondition(sent?.value(forHTTPHeaderField: "authorization") == "Bearer s3cret")
    precondition(sent?.value(forHTTPHeaderField: "x-two") == "s3cret-s3cret")
    precondition(sent?.value(forHTTPHeaderField: "content-type") == "text/plain;charset=UTF-8")
    precondition(sent?.httpBody == Data("one\n\ntwo".utf8))
    for url in [
      "https://league.example", "HTTPS://League.Example/a", "https://league.example:443/a",
      "http://localhost:8080/a",
    ] { precondition(read(url, "", "") != nil, url) }
    for url in [
      "https://evil.example/", "https://league.example.evil.example/", "http://league.example/",
      "https://league.example:444/", "https://league.example@evil.example/",
      "https://user:key@league.example/", "https://evil.example\\@league.example/",
      "https://evil.example#@league.example/", "https://evil.example?@league.example/",
      "https://league.example%2eevil.example/", "https:league.example/", "//league.example/", "/a",
      "http://localhost/", "",
    ] { precondition(read(url, "", "") == nil, url) }
    for value in [
      "{secret:undeclared}", "{secret:absent}", "{secret:empty}", "{secret:split}", "{secret:}",
      "{secret:session", "{secret:session}{secret:other}",
    ] { precondition(read("https://league.example/", "x-key", value, "", "") == nil, value) }
    precondition(read("https://league.example/", "x-key", "", "") == nil, "a name without a value")

    /// The header that carries the token of a login whose record ends in `rest`.
    func bearer(
      _ rest: String, token: String = "new", tag: String? = nil, slot: Int = 1,
      to host: String = "league.example"
    ) -> String? {
      let record = #"{"v":1,"access_secret":"auth.access_token","slot":\#(slot),"rev":3,\#(rest)}"#
      let hash = SHA256.hash(data: Data("\(record)\n\(token)".utf8))
      let line = tag ?? hash.map { String(format: "%02x", $0) }.joined() + "\n"
      records = [
        "auth.session": record, "auth.slot.0123456789abcdef.\(1 - slot)": "tag\nold",
        "auth.slot.0123456789abcdef.\(slot)": line + token,
      ]
      return read(
        "https://\(host)/", "authorization", "Bearer {secret:auth.access_token}", "", "")?
        .value(forHTTPHeaderField: "authorization")
    }
    let now = Int(Date().timeIntervalSince1970)
    for end in ["null", "\(now + 60)", #"{"secs":\#(now + 60),"nanos":5}"#] {
      precondition(bearer(#""expires_at":\#(end)"#) == "Bearer new", end)
    }
    for end in ["\(now - 1)", #"{"secs":\#(now - 1),"nanos":5}"#, #""later""#] {
      precondition(bearer(#""expires_at":\#(end)"#) == nil, end)
    }
    let kept = #""expires_at":null"#
    for tag in ["", "0123\n"] {
      precondition(bearer(kept, tag: tag) == nil, "the token of another login")
    }
    precondition(bearer(kept, slot: 0) == "Bearer new")
    for slot in [-1, 2] { precondition(bearer(kept, slot: slot) == nil, "no such slot") }
    let ended = #"{"v":1,"state":"signed_out","rev":4,"access_secret":"auth.access_token"}"#
    for next in [nil, ended, #"{"v":1,"access_secret":"auth.access_token","slot":0,"rev":4}"#] {
      meanwhile = ["auth.session": next]
      precondition(bearer(kept) == nil, "the login changed after the token was read")
    }
    meanwhile = [:]

    // The login is read for a header that takes its token, and only then.
    precondition(bearer(kept) == "Bearer new" && loginReads > 0)
    for (now, value) in [
      (records, "{secret:session}"), (records, "plain"),
      (["auth.session": ended], "{secret:session}"),
    ] {
      records = now
      loginReads = 0
      precondition(read("https://league.example/", "x-key", value, "", "") != nil, value)
      precondition(loginReads == 0, "a request without the token read the login")
    }
    records = ["auth.session": ended]
    let named = ["https://league.example/", "authorization", "{secret:auth.access_token}", "", ""]
    precondition(request(Data(named.joined(separator: "\n").utf8)) == nil, "signed out")

    let pair = #""pair":["https://league.example/api","b","https://Scores.example/v1"],"# + kept
    precondition(bearer(pair, token: "one\ntwo") == "Bearer one")
    precondition(bearer(pair, token: "one\ntwo", to: "scores.example") == "Bearer two")
    precondition(bearer(pair, token: "one\ntwo", to: "other.example") == nil, "a third API")
    for wrong in [
      #""pair":["https://league.example/api","https://scores.example/v1"],"#,
      #""pair":["https://league.example/api","b","c","https://scores.example/v1"],"#,
    ] { precondition(bearer(wrong + kept, token: "one\ntwo") == nil, "not a pair") }
  }
}
