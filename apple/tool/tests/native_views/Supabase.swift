import ExactAppModules
import Foundation
import os

import struct ExactModules.CallContext

private final class Store: SessionStore {
  let data = OSAllocatedUnfairLock<Data?>(initialState: nil)
  let writable = OSAllocatedUnfairLock(initialState: true)

  func read(_ service: String) throws -> Data? { data.withLock { $0 } }

  func save(_ service: String, _ value: Data) throws {
    guard writable.withLock({ $0 }) else { throw Failure.storage }
    data.withLock { $0 = value }
  }
}

private actor Service {
  let user = UUID().uuidString.lowercased()
  var calls: [String] = []
  var photo: String?
  var lost = false

  func serve(_ request: URLRequest) throws -> (Int, Data) {
    let url = request.url!
    precondition(url.host == "project.supabase.co")
    precondition(request.value(forHTTPHeaderField: "apikey") == "sb_publishable_test")
    let bearer = request.value(forHTTPHeaderField: "Authorization")
    let route = request.httpMethod! + " " + url.path + (url.query.map { "?" + $0 } ?? "")
    calls.append(route)
    func grant(_ n: Int, _ lifetime: Int, _ guest: Bool = true, owner: String? = nil) throws -> (
      Int, Data
    ) {
      let reply: [String: Any] = [
        "access_token": "access-\(n)", "refresh_token": "refresh-\(n)", "expires_in": lifetime,
        "user": ["is_anonymous": guest, "id": owner ?? user],
      ]
      return (200, try JSONSerialization.data(withJSONObject: reply))
    }
    func object() throws -> [String: Any] {
      try JSONSerialization.jsonObject(with: request.httpBody!) as! [String: Any]
    }
    switch route {
    case "POST /auth/v1/signup":
      precondition(bearer == nil)
      return try grant(1, 60)
    case "POST /auth/v1/token?grant_type=refresh_token":
      let body = try object()
      precondition(bearer == nil)
      if body["refresh_token"] as? String == "refresh-3" { return try grant(4, 3600, false) }
      precondition(body["refresh_token"] as? String == "refresh-1")
      return try grant(2, 3600)
    case "POST /auth/v1/token?grant_type=id_token":
      let body = try object()
      precondition(bearer == "Bearer access-2" && body["link_identity"] as? Bool == true)
      precondition(
        body["provider"] as? String == "apple" && body["nonce"] as? String == "test-nonce")
      precondition(request.value(forHTTPHeaderField: "X-Supabase-Api-Version") == "2024-01-01")
      switch body["id_token"] as? String {
      case "taken": return (422, Data(#"{"code":"identity_already_exists"}"#.utf8))
      case "changed": return try grant(3, 60, false, owner: UUID().uuidString)
      case "available": return try grant(3, 60, false)
      case "blocked": return (422, Data("<html></html>".utf8))
      default: return (422, Data(#"{"code":"validation_failed"}"#.utf8))
      }
    case "POST /rest/v1/notes":
      precondition(bearer == "Bearer access-2")
      return (201, Data())
    case "GET /rest/v1/notes?select=id,body&order=created.desc,id.desc&limit=100":
      precondition(bearer == "Bearer access-4")
      return (200, Data(#"[{"id":"1","body":"first"}]"#.utf8))
    case "PATCH /rest/v1/notes?select=id&id=eq.\(user)",
      "DELETE /rest/v1/notes?select=id&id=eq.\(user)":
      precondition(request.value(forHTTPHeaderField: "Prefer") == "return=representation")
      return (200, Data((request.httpMethod == "PATCH" ? "[{}]" : "[]").utf8))
    case "POST /rest/v1/notes?on_conflict=id":
      precondition(request.value(forHTTPHeaderField: "Prefer") == "resolution=merge-duplicates")
      let rows = try JSONSerialization.jsonObject(with: request.httpBody!) as! [[String: String]]
      precondition(rows == [["id": user, "body": "saved"]])
      return (201, Data())
    case let upload where upload.hasPrefix("POST /storage/v1/object/photos/\(user)/"):
      precondition(request.value(forHTTPHeaderField: "x-upsert") == "true")
      precondition(request.value(forHTTPHeaderField: "Content-Type") == "image/jpeg")
      precondition(request.httpBody == Data([255, 216, 255, 224]))
      photo = url.lastPathComponent
      if !lost {
        lost = true
        throw URLError(.networkConnectionLost)
      }
      return (200, Data())
    case "POST /storage/v1/object/list/photos":
      let body = try object()
      precondition(body["prefix"] as? String == user + "/")
      return (
        200, try JSONSerialization.data(withJSONObject: [["name": photo!], ["name": "../wrong"]])
      )
    case let sign where sign.hasPrefix("POST /storage/v1/object/sign/photos/\(user)/"):
      let body = try object()
      precondition(body["expiresIn"] as? Int == 3600 && url.lastPathComponent == photo)
      let signed = "/object/sign/photos/\(user)/\(photo!)?token=temporary"
      return (200, try JSONSerialization.data(withJSONObject: ["signedURL": signed]))
    case "POST /functions/v1/describe-photo":
      let body = try object()
      precondition(body["path"] as? String == user + "/" + photo!)
      return (200, Data(#"{"text":"clouds"}"#.utf8))
    case "POST /functions/v1/summarize-notes":
      return (200, Data(#"{"text":"one note"}"#.utf8))
    case "DELETE /storage/v1/object/photos":
      let body = try object()
      precondition(body["prefixes"] as? [String] == [user + "/" + photo!])
      return (200, Data("[{}]".utf8))
    case "POST /auth/v1/logout?scope=local":
      precondition(bearer == "Bearer access-4")
      return (503, Data())
    default: fatalError(route)
    }
  }
}

@main
enum Probe {
  @MainActor
  static func main() async throws {
    let root = FileManager.default.temporaryDirectory.appending(path: UUID().uuidString)
    defer { try? FileManager.default.removeItem(at: root) }
    let service = Service()
    let store = Store()
    let api = Project(
      project: "project", key: "sb_publishable_test", store: store, support: root,
      cache: root.appending(path: "cache"),
      exchange: { try await service.serve($0) })
    let context = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app, userActivation: false,
      foreground: true)
    // Each call gets a fresh provider. Only the saved login survives.
    func call(_ name: String, _ args: [String: Any]) async throws -> String {
      let provider = SupabaseModule(context: ExactModuleContext())
      provider.api = api
      let bytes = try JSONSerialization.data(withJSONObject: args)
      let reply = try await LocalSupabaseInvoke(provider, name, context, bytes)
      return String(decoding: reply, as: UTF8.self)
    }
    func check(_ ok: Bool) { precondition(ok) }
    func refused(_ name: String, _ args: [String: Any]) async {
      do {
        _ = try await call(name, args)
        fatalError("accepted \(name)")
      } catch {}
    }
    let open = ["createAfterSignOut": false]
    store.writable.withLock { $0 = false }
    await refused("openSession", open)
    check(await service.calls.isEmpty)
    store.writable.withLock { $0 = true }
    let first = try await call("openSession", open)
    let id = try JSONDecoder().decode(String.self, from: Data(first.utf8))
    check(UUID(uuidString: id) != nil && id != service.user)
    let login = ["login": id]
    let batch: [String: Any] = ["login": id, "bodies": ["first"]]
    store.writable.withLock { $0 = false }
    await refused("pushNotes", batch)
    check(await service.calls.count == 2)
    store.writable.withLock { $0 = true }
    check(try await call("pushNotes", batch) == "true")
    func identity(_ token: String) -> [String: String] {
      ["login": id, "idToken": token, "nonce": "test-nonce"]
    }
    await refused("linkApple", identity("changed"))
    await refused("linkApple", identity("invalid"))
    await refused("linkApple", identity("blocked"))
    check(try await call("linkApple", identity("taken")) == "false")
    check(try await call("openSession", open) == first)
    check(try await call("linkApple", identity("available")) == "true")
    check(try await call("openSession", open) == first)
    async let a = api.request(id) { $0.access }
    async let b = api.request(id) { $0.access }
    check(try await [a, b] == ["access-4", "access-4"])
    check(try await call("renewSession", login) == "true")
    check(try await call("listNotes", login).contains("first"))
    await refused("removeNote", ["login": id, "id": "bad&more"])
    await refused("uploadPhoto", ["login": id, "photo": "../photo.jpg"])
    let row = ["id": service.user, "body": "saved"]
    check(try await call("updateNote", ["login": id, "note": row]) == "true")
    check(try await call("removeNote", ["login": id, "id": service.user]) == "false")
    check(try await call("saveNotes", ["login": id, "notes": [row]]) == "true")
    check(try await call("summarizeNotes", login).contains("one note"))
    let picked = Data([255, 216, 255, 224])
    let name = try await api.keepPhoto(picked, for: id)
    let photo = ["login": id, "photo": name]
    await refused("uploadPhoto", photo)
    check(try await call("uploadPhoto", photo) == "true")
    await refused("uploadPhoto", photo)
    let listing = try await call("listPhotos", login)
    check(try JSONDecoder().decode([String].self, from: Data(listing.utf8)) == [name])
    check(try await call("photoUrl", photo).contains(name + "?token=temporary"))
    check(try await call("describePhoto", photo).contains("clouds"))
    check(try await call("removePhoto", photo) == "true")
    check(try await call("signOut", login) == "false")
    // The picker was open while another window signed out.
    do {
      _ = try await api.keepPhoto(picked, for: id)
      fatalError("kept a photo after sign-out")
    } catch Failure.invalid {}
    check(!FileManager.default.fileExists(atPath: api.photos.path))
    check(try await call("openSession", open) == "\"\"")
    await refused("pushNotes", batch)
    await refused("signOut", login)
    store.data.withLock { $0 = Data("broken".utf8) }
    await refused("openSession", open)
    check(await service.calls.count == 22)
  }
}
