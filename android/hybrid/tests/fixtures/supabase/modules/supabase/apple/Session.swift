import Foundation
import Security

protocol SessionStore: Sendable {
  func read(_ service: String) throws -> Data?
  func save(_ service: String, _ data: Data) throws
}

struct Keychain: SessionStore {
  private func item(_ service: String) -> [String: Any] {
    [
      kSecClass as String: kSecClassGenericPassword,
      kSecAttrService as String: service,
      kSecAttrAccount as String: "session",
      kSecUseDataProtectionKeychain as String: true,
    ]
  }

  func read(_ service: String) throws -> Data? {
    var query = item(service)
    query[kSecReturnData as String] = true
    var value: CFTypeRef?
    let status = SecItemCopyMatching(query as CFDictionary, &value)
    if status == errSecItemNotFound { return nil }
    guard status == errSecSuccess, let data = value as? Data else { throw Failure.storage }
    return data
  }

  func save(_ service: String, _ data: Data) throws {
    let query = item(service)
    let fields: [String: Any] = [
      kSecValueData as String: data,
      kSecAttrAccessible as String: kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly,
    ]
    var status = SecItemUpdate(query as CFDictionary, fields as CFDictionary)
    if status == errSecItemNotFound {
      status = SecItemAdd(query.merging(fields) { _, new in new } as CFDictionary, nil)
    }
    guard status == errSecSuccess else { throw Failure.storage }
  }
}

enum Failure: Error {
  case storage, invalid, conflict, refused
}

private final class NoRedirect: NSObject, URLSessionTaskDelegate {
  func urlSession(
    _ session: URLSession, task: URLSessionTask,
    willPerformHTTPRedirection response: HTTPURLResponse,
    newRequest request: URLRequest, completionHandler: @escaping @Sendable (URLRequest?) -> Void
  ) {
    completionHandler(nil)
  }
}

private final class Connection: Sendable {
  private let session = URLSession(configuration: .ephemeral)

  deinit { session.invalidateAndCancel() }

  func send(_ request: URLRequest) async throws -> (Int, Data) {
    let (bytes, response) = try await session.bytes(for: request, delegate: NoRedirect())
    guard let http = response as? HTTPURLResponse else { throw Failure.refused }
    var data = Data()
    for try await byte in bytes {
      guard data.count < 4 << 20 else { throw Failure.refused }
      data.append(byte)
    }
    return (http.statusCode, data)
  }
}

// An unsigned Mac app can read "not found" but cannot add an item. Save this before signup.
private let unused = Data("new".utf8)

struct Login: Codable, Sendable {
  let id, userID, access, refresh: String
  let expires: TimeInterval
}

struct Project: Sendable {
  let project, key: String
  var store: any SessionStore = Keychain()
  var support = URL.applicationSupportDirectory.appending(
    path: Bundle.main.bundleIdentifier ?? "batches")
  var cache = URL.cachesDirectory
  var exchange: @Sendable (URLRequest) async throws -> (Int, Data) = Connection().send
  var origin: String { "https://\(project).supabase.co" }
  var service: String { "\(Bundle.main.bundleIdentifier ?? "batches").supabase.\(project)" }
  var photos: URL { cache.appending(path: service) }

  // The lock spans the network waits too. Two windows must never spend the same refresh token.
  func locked<T: Sendable>(_ work: @Sendable () async throws -> T) async throws -> T {
    guard project.wholeMatch(of: /[a-z0-9]+/) != nil, key.hasPrefix("sb_publishable_") else {
      throw Failure.invalid
    }
    try FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
    let fd = await withCheckedContinuation { reply in
      DispatchQueue.global().async {
        let path = support.appending(path: service)
        reply.resume(
          returning: Darwin.open(path.path, O_CREAT | O_RDWR | O_EXLOCK | O_CLOEXEC, 0o600))
      }
    }
    guard fd >= 0 else { throw Failure.storage }
    defer { close(fd) }
    try Task.checkCancellation()
    return try await work()
  }

  @discardableResult
  func send(
    _ method: String, _ path: String, _ access: String? = nil, body: Any? = nil,
    prefer: String? = nil, image: String? = nil
  ) async throws -> Data {
    guard let url = URL(string: origin + path) else { throw Failure.invalid }
    var request = URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData)
    request.timeoutInterval = image != nil || path.hasPrefix("/functions/") ? 60 : 10
    request.httpMethod = method
    request.httpShouldHandleCookies = false
    request.setValue(key, forHTTPHeaderField: "apikey")
    if let access { request.setValue("Bearer " + access, forHTTPHeaderField: "Authorization") }
    request.setValue(prefer, forHTTPHeaderField: "Prefer")
    if let image {
      request.setValue("true", forHTTPHeaderField: "x-upsert")
      request.setValue(image, forHTTPHeaderField: "Content-Type")
      guard let bytes = body as? Data, !bytes.isEmpty else { throw Failure.invalid }
      request.httpBody = bytes
    } else if let body {
      request.setValue("application/json", forHTTPHeaderField: "Content-Type")
      request.httpBody = try JSONSerialization.data(
        withJSONObject: body, options: .withoutEscapingSlashes)
    }
    let linking = path == "/auth/v1/token?grant_type=id_token"
    if linking { request.setValue("2024-01-01", forHTTPHeaderField: "X-Supabase-Api-Version") }
    let (status, data) = try await exchange(request)
    if linking, status == 422,
      let error = try JSONSerialization.jsonObject(with: data) as? [String: Any],
      error["code"] as? String == "identity_already_exists"
    {
      throw Failure.conflict
    }
    guard (200...299).contains(status) else { throw Failure.refused }
    return data
  }

  private func authenticate(_ previous: Login? = nil, apple: [String: String]? = nil) async throws
    -> Login
  {
    struct Grant: Decodable {
      struct User: Decodable {
        let id: UUID
        let isAnonymous: Bool
      }
      let user: User
      let accessToken, refreshToken: String
      let expiresAt, expiresIn: TimeInterval?
    }
    let started = Date().timeIntervalSince1970
    let data: Data
    if let previous, let apple {
      var claim: [String: Any] = apple
      claim["link_identity"] = true
      data = try await send(
        "POST", "/auth/v1/token?grant_type=id_token", previous.access, body: claim)
    } else if let previous {
      data = try await send(
        "POST", "/auth/v1/token?grant_type=refresh_token", body: ["refresh_token": previous.refresh]
      )
    } else {
      data = try await send("POST", "/auth/v1/signup", body: ["data": [String: String]()])
    }
    let decoder = JSONDecoder()
    decoder.keyDecodingStrategy = .convertFromSnakeCase
    let grant = try decoder.decode(Grant.self, from: data)
    let user = grant.user.id.uuidString.lowercased()
    let expires = grant.expiresAt ?? started + (grant.expiresIn ?? 0)
    guard previous.map({ user == $0.userID }) ?? grant.user.isAnonymous,
      apple == nil || !grant.user.isAnonymous, expires > started,
      grant.accessToken.wholeMatch(of: /[A-Za-z0-9._~\-]+/) != nil, !grant.refreshToken.isEmpty
    else { throw Failure.invalid }
    return Login(
      id: previous?.id ?? UUID().uuidString, userID: user, access: grant.accessToken,
      refresh: grant.refreshToken, expires: expires)
  }

  private func save(_ login: Login?) throws {
    try store.save(service, JSONEncoder().encode(login))
  }

  func open(_ again: Bool) async throws -> String {
    try await locked {
      let data = try store.read(service)
      if data == nil { try store.save(service, unused) }
      if let data, data != unused {
        if let login = try JSONDecoder().decode(Login?.self, from: data) { return login.id }
        if !again { return "" }
      }
      let login = try await authenticate()
      try save(login)
      return login.id
    }
  }

  private func saved() throws -> Login? {
    guard let data = try store.read(service), data != unused else { return nil }
    return try JSONDecoder().decode(Login?.self, from: data)
  }

  func signedIn() throws -> String? { try saved()?.id }

  private func current(_ id: String) throws -> Login {
    guard let login = try saved(), login.id == id else { throw Failure.invalid }
    return login
  }

  private func fresh(_ login: Login, persist: Bool) async throws -> Login {
    if login.expires > Date().timeIntervalSince1970 + 60 { return login }
    let rotated = try await authenticate(login)
    guard rotated.expires > Date().timeIntervalSince1970 + 60 else { throw Failure.invalid }
    if persist { try save(rotated) }
    return rotated
  }

  func request<T: Sendable>(_ id: String, _ work: @Sendable (Login) async throws -> T) async throws
    -> T
  {
    try await locked {
      let ready = try await fresh(current(id), persist: true)
      return try await work(ready)
    }
  }

  func link(_ id: String, token: String, nonce: String) async throws -> Bool {
    guard !token.isEmpty, !nonce.isEmpty else { throw Failure.invalid }
    return try await request(id) { login in
      do {
        let linked = try await authenticate(
          login, apple: ["provider": "apple", "id_token": token, "nonce": nonce])
        try save(linked)
        return true
      } catch Failure.conflict { return false }
    }
  }

  func signOut(_ id: String) async throws -> Bool {
    try await locked {
      let login = try current(id)
      try save(nil)
      try? FileManager.default.removeItem(at: photos)
      do {
        let ready = try await fresh(login, persist: false)
        try await send(
          "POST", "/auth/v1/logout?scope=local", ready.access, body: [String: String]())
        return true
      } catch { return false }
    }
  }
}
