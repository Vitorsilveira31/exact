import CryptoKit
import Foundation
import Security

struct ShareLogin {
  let token: String
  /// Whether the app still has this login and its token has not expired.
  let isCurrent: () -> Bool
}

/// The one request of a share. The build writes the origins and secrets that share.ts declares.
extension Controller {
  nonisolated static func send(_ reply: Data, _ deadline: ShareDeadline) async -> ShareAnswer? {
    guard let budget = deadline.budget(), let request = request(reply) else { return nil }
    let configuration = URLSessionConfiguration.ephemeral
    configuration.httpCookieStorage = nil
    configuration.urlCache = nil
    configuration.timeoutIntervalForResource = Double(budget) / 1000
    let session = URLSession(
      configuration: configuration, delegate: NoRedirects(), delegateQueue: nil)
    defer { session.invalidateAndCancel() }
    do {
      let (bytes, response) = try await session.bytes(for: request)
      guard let status = (response as? HTTPURLResponse)?.statusCode else { return nil }
      var body = Data()
      for try await byte in bytes {
        guard body.count < shareLimit else { return nil }
        body.append(byte)
      }
      return (UInt16(status), body)
    } catch {
      return nil
    }
  }

  /// Reads the URL and the header pairs, one per line, then an empty line and the body.
  private nonisolated static func request(_ reply: Data) -> URLRequest? {
    guard let end = reply.range(of: Data("\n\n".utf8)) else { return nil }
    let lines = String(decoding: reply[..<end.lowerBound], as: UTF8.self).components(
      separatedBy: "\n")
    guard lines.count % 2 == 1, let url = URL(string: lines[0]), admits(url) else { return nil }
    var request = URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData)
    request.httpMethod = "POST"
    request.httpBody = Data(reply[end.upperBound...])
    request.setValue("text/plain;charset=UTF-8", forHTTPHeaderField: "content-type")
    var login: ShareLogin?
    let token = {
      login = login ?? Self.login(url)
      return login?.token
    }
    for at in stride(from: 1, to: lines.count, by: 2) {
      guard let value = fill(lines[at + 1], token) else { return nil }
      request.setValue(value, forHTTPHeaderField: lines[at])
    }
    // The app can end, replace or refresh the login while this process reads its token.
    guard login?.isCurrent() != false else { return nil }
    return request
  }

  private nonisolated static func admits(_ url: URL) -> Bool {
    guard let origin = origin(url),
      let origins = Bundle.main.object(forInfoDictionaryKey: "ExactShareOrigins") as? [String]
    else { return false }
    return origins.contains(origin)
  }

  private nonisolated static func origin(_ url: URL) -> String? {
    guard let parts = URLComponents(url: url, resolvingAgainstBaseURL: true),
      parts.user == nil, parts.password == nil,
      let scheme = parts.scheme?.lowercased(), let host = parts.encodedHost?.lowercased()
    else { return nil }
    return "\(scheme)://\(host):\(parts.port ?? (scheme == "https" ? 443 : 80))"
  }

  /// Puts a kept secret where a header names it. The handler never sees the value.
  private nonisolated static func fill(_ value: String, _ token: () -> String?) -> String? {
    var filled = ""
    var rest = value[...]
    while let open = rest.range(of: "{secret:") {
      guard let close = rest[open.upperBound...].firstIndex(of: "}"),
        let secret = secret(String(rest[open.upperBound..<close]), token)
      else { return nil }
      filled += rest[..<open.lowerBound] + secret
      rest = rest[rest.index(after: close)...]
    }
    return filled + rest
  }

  private nonisolated static func secret(_ name: String, _ token: () -> String?) -> String? {
    guard
      let names = Bundle.main.object(forInfoDictionaryKey: "ExactShareSecrets") as? [String],
      let service = Bundle.main.object(forInfoDictionaryKey: "ExactShareSecretService") as? String,
      names.contains(name)
    else { return nil }
    let session = Bundle.main.object(forInfoDictionaryKey: "ExactShareSession") as? [String]
    guard let text = session?.first == name ? token() : kept(name, service), !text.isEmpty,
      !text.unicodeScalars.contains(where: { $0.properties.generalCategory == .control })
    else { return nil }
    return text
  }

  /// The login of the app's own sign-in, with its token for `url`. The login's record names the
  /// slot that holds the token (auth/oauth/src/session.rs). Only the app refreshes a token, so an
  /// expired one leaves the share to the app.
  private nonisolated static func login(_ url: URL) -> ShareLogin? {
    guard
      let session = Bundle.main.object(forInfoDictionaryKey: "ExactShareSession") as? [String],
      session.count == 2,
      let app = Bundle.main.object(forInfoDictionaryKey: "ExactShareSecretService") as? String
    else { return nil }
    let service = app + "/credentials"
    guard let record = kept("auth.session", service),
      let login = try? JSONSerialization.jsonObject(with: Data(record.utf8)) as? [String: Any],
      login["v"] as? Int == 1, login["access_secret"] as? String == session[0],
      let slot = login["slot"] as? Int, 0...1 ~= slot, let end = end(login["expires_at"]),
      // The first line ties the token to this record.
      let lines = kept("\(session[1])\(slot)", service)?.split(separator: "\n", maxSplits: 1),
      lines.count == 2,
      lines[0]
        == SHA256.hash(data: Data("\(record)\n\(lines[1])".utf8))
        .map({ String(format: "%02x", $0) }).joined()
    else { return nil }
    var token = lines[1]
    // A login for two APIs keeps one token for each: [resource, client, resource].
    if let pair = login["pair"] as? [String] {
      let tokens = token.split(separator: "\n")
      let origins = [pair.first, pair.last].map { $0.flatMap(URL.init).flatMap(origin) }
      guard tokens.count == 2, pair.count == 3, let target = origin(url),
        let at = origins.firstIndex(of: target)
      else { return nil }
      token = tokens[at]
    }
    return ShareLogin(token: String(token)) {
      kept("auth.session", service) == record && Date().timeIntervalSince1970 < end
    }
  }

  /// Seconds since 1970, or nil for a time that this version cannot read.
  private nonisolated static func end(_ value: Any?) -> Double? {
    if value is NSNull { return .infinity }
    if let precise = value as? [String: Double], let seconds = precise["secs"] {
      return seconds + (precise["nanos"] ?? 0) / 1e9
    }
    return value as? Double
  }

  private nonisolated static func kept(_ name: String, _ service: String) -> String? {
    let query: [CFString: Any] = [
      kSecClass: kSecClassGenericPassword, kSecAttrService: service, kSecAttrAccount: name,
      kSecUseDataProtectionKeychain: true, kSecReturnData: true, kSecMatchLimit: kSecMatchLimitOne,
    ]
    var found: CFTypeRef?
    guard SecItemCopyMatching(query as CFDictionary, &found) == errSecSuccess,
      let data = found as? Data
    else { return nil }
    return String(data: data, encoding: .utf8)
  }
}

/// A redirect answers the handler with its 3xx status. Following it could leave the origin.
private final class NoRedirects: NSObject, URLSessionTaskDelegate {
  func urlSession(
    _ session: URLSession, task: URLSessionTask,
    willPerformHTTPRedirection response: HTTPURLResponse, newRequest request: URLRequest
  ) async -> URLRequest? { nil }
}
