import Foundation
import UniformTypeIdentifiers

struct FileDropFilter: Sendable {
  let types: [String]

  init?(_ row: ExactSceneDropTarget, in scene: Snapshot) {
    var count = 0
    let end = Int(row.type_end)
    guard end > 0,
      let start = exact_snapshot_side_text(
        scene.raw, SceneTable.droptarget.rawValue, UInt64(row.node), &count), end <= count
    else { return nil }
    let policy = String(decoding: UnsafeBufferPointer(start: start, count: end), as: UTF8.self)
    types = policy.lowercased().split(separator: ",").map {
      $0.trimmingCharacters(in: .whitespacesAndNewlines)
    }
    guard !types.contains(where: { $0.hasPrefix("x-exact/") && $0 != "x-exact/file" })
    else { return nil }
  }

  /// On release, a file that is gone passes unless its name shows a wrong type. Its copy then fails.
  func accepts(_ url: URL, hovering: Bool) -> Bool {
    guard url.isFileURL else { return true }
    return accepts(name: url.lastPathComponent) {
      if let type = UTType(filenameExtension: url.pathExtension)?.preferredMIMEType {
        return type
      }
      guard !hovering else { return nil }
      guard let values = try? url.resourceValues(forKeys: [.contentTypeKey]) else { return nil }
      return values.contentType?.preferredMIMEType ?? ""
    }
  }

  func accepts(name: String?, mimeType: () -> String?) -> Bool {
    let name = name?.lowercased()
    var needsType = false
    for token in types {
      if token == "files" || token == "*/*" || token == "x-exact/file" { return true }
      if token.hasPrefix(".") {
        if name?.hasSuffix(token) ?? true { return true }
      } else {
        needsType = true
      }
    }
    guard needsType else { return false }
    guard let mime = mimeType()?.lowercased() else { return true }
    return types.contains { token in
      token.hasSuffix("/*") ? mime.hasPrefix(token.dropLast()) : token == mime
    }
  }
}
