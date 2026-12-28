import CryptoKit
import Foundation

import struct ExactModules.CallContext

private let bucket = "/storage/v1/object"
private let types = [
  "jpg": "image/jpeg", "png": "image/png", "webp": "image/webp", "heic": "image/heic",
]
private let limit = 10 << 20

func photoName(_ name: String) throws -> String {
  guard name.wholeMatch(of: /[0-9a-f]{64}\.(jpg|png|webp|heic)/) != nil else {
    throw Failure.invalid
  }
  return name
}

func readPhoto(_ url: URL) throws -> Data {
  let file = try FileHandle(forReadingFrom: url)
  defer { try? file.close() }
  guard let bytes = try file.read(upToCount: limit + 1), (1...limit).contains(bytes.count) else {
    throw Failure.invalid
  }
  return bytes
}

private func suffix(_ bytes: Data) throws -> String {
  if bytes.starts(with: [255, 216, 255]) { return "jpg" }
  if bytes.starts(with: [137, 80, 78, 71, 13, 10, 26, 10]) { return "png" }
  let brand = String(decoding: bytes.dropFirst(4).prefix(8), as: UTF8.self)
  if bytes.starts(with: "RIFF".utf8), bytes.dropFirst(8).starts(with: "WEBP".utf8) { return "webp" }
  if ["ftypheic", "ftypheix", "ftyphevc", "ftyphevx", "ftypmif1", "ftypmsf1"].contains(brand) {
    return "heic"
  }
  throw Failure.invalid
}

extension Project {
  /// Keep a picked photo until it is uploaded, unless another window signed out meanwhile.
  func keepPhoto(_ read: @autoclosure @Sendable () throws -> Data, for login: String?) async throws
    -> String
  {
    try await locked {
      guard try signedIn() == login else { throw Failure.invalid }
      let bytes = try read()
      let digest = SHA256.hash(data: bytes).map { String(format: "%02x", $0) }.joined()
      let name = try digest + "." + suffix(bytes)
      try FileManager.default.createDirectory(at: photos, withIntermediateDirectories: true)
      try bytes.write(to: photos.appending(path: name), options: .atomic)
      return name
    }
  }
}

extension SupabaseModule {
  func uploadPhoto(context: CallContext, args: LocalSupabase_UploadPhotoArgs) async throws -> Bool {
    try await api.request(args.login) { [api] login in
      let name = try photoName(args.photo)
      let file = api.photos.appending(path: name)
      let bytes = try readPhoto(file)
      guard let type = types[file.pathExtension] else { throw Failure.invalid }
      try await api.send(
        "POST", "\(bucket)/photos/\(login.userID)/\(name)", login.access, body: bytes, image: type)
      try? FileManager.default.removeItem(at: file)
      return true
    }
  }

  func listPhotos(context: CallContext, args: LocalSupabase_ListPhotosArgs) async throws -> [String]
  {
    try await api.request(args.login) { [api] login in
      let query: [String: Any] = [
        "prefix": login.userID + "/", "limit": 100, "offset": 0,
        "sortBy": ["column": "created_at", "order": "desc"],
      ]
      let data = try await api.send("POST", bucket + "/list/photos", login.access, body: query)
      struct Object: Decodable { let name: String }
      return try JSONDecoder().decode([Object].self, from: data).compactMap {
        try? photoName($0.name)
      }
    }
  }

  func photoUrl(context: CallContext, args: LocalSupabase_PhotoUrlArgs) async throws -> String {
    try await api.request(args.login) { [api] login in
      let path = try "/object/sign/photos/\(login.userID)/\(photoName(args.photo))"
      let data = try await api.send(
        "POST", "/storage/v1" + path, login.access, body: ["expiresIn": 3600])
      struct Link: Decodable { let signedURL: String }
      let address = try JSONDecoder().decode(Link.self, from: data).signedURL
      guard address.hasPrefix(path + "?token=") else { throw Failure.invalid }
      return api.origin + "/storage/v1" + address
    }
  }

  func removePhoto(context: CallContext, args: LocalSupabase_RemovePhotoArgs) async throws -> Bool {
    try await api.request(args.login) { [api] login in
      let path = try login.userID + "/" + photoName(args.photo)
      let data = try await api.send(
        "DELETE", bucket + "/photos", login.access, body: ["prefixes": [path]])
      guard let deleted = try JSONSerialization.jsonObject(with: data) as? [[String: Any]] else {
        throw Failure.invalid
      }
      return deleted.count == 1
    }
  }
}
