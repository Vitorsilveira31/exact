import Foundation
import UniformTypeIdentifiers

// The document picker hands us temporary copies. Finish the entire selection
// before exposing any of it to Contract. Never put a provider URL in an event.
struct PickedFiles: Sendable {
  let directory: URL
  let paths: [(path: String, suffix: String)]
  let payload: String

  #if DEVELOPMENT
    @MainActor private static let warnings = NSObject()
  #endif

  @MainActor static func types(_ accept: String, owner: AnyObject? = nil) -> [UTType] {
    let types: [UTType] = accept.split(separator: ",").flatMap { part -> [UTType] in
      let token = part.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
      switch token {
      case "*/*": return [.data]
      case "image/*": return [.image]
      case "video/*": return [.movie]
      case "audio/*": return [.audio]
      default:
        guard !token.isEmpty else { return [] }
        if token.hasPrefix(".") {
          let matches = UTType.types(
            tag: String(token.dropFirst()), tagClass: .filenameExtension, conformingTo: .data
          ).filter(\.isDeclared)
          if !matches.isEmpty { return matches }
        } else if let type = UTType(mimeType: token), !type.isDynamic {
          return [type]
        }
        #if DEVELOPMENT
          if let owner {
            let key = UnsafeRawPointer(Unmanaged.passUnretained(warnings).toOpaque())
            let seen = objc_getAssociatedObject(owner, key) as? NSMutableSet ?? NSMutableSet()
            if !seen.contains(token) {
              seen.add(token)
              objc_setAssociatedObject(owner, key, seen, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
              print("Ignoring unknown file input accept type \(token)")
            }
          }
        #endif
        return []
      }
    }
    var seen = Set<UTType>()
    return types.isEmpty ? [.data] : types.filter { seen.insert($0).inserted }
  }

  /// A new place for the copies of one selection.
  static func directory(under root: URL) -> URL {
    root.appendingPathComponent("picked").appendingPathComponent(UUID().uuidString)
  }

  static func copy(_ urls: [URL], under root: URL) throws -> Self {
    try copy(urls, to: directory(under: root))
  }

  static func copy(_ urls: [URL], to directory: URL) throws -> Self {
    guard !urls.isEmpty else { throw CocoaError(.fileReadUnknown) }
    let manager = FileManager.default
    try manager.createDirectory(at: directory, withIntermediateDirectories: true)
    do {
      let parts = try urls.enumerated().map { index, url in
        try Part(url, at: index, in: directory)
      }
      return Self(directory: directory, parts: parts)
    } catch {
      try? manager.removeItem(at: directory)
      throw error
    }
  }

  struct Part: Sendable {
    let path: String
    let suffix: String
    let fields: [String]

    // Picked.size crosses the engine boundary as an exact integer in a Double.
    static func checkedSize(_ size: Int?) throws -> Int {
      guard let size, (0..<(1 << 53)).contains(size) else { throw CocoaError(.fileReadUnknown) }
      return size
    }

    init(_ url: URL, at index: Int, in directory: URL) throws {
      let manager = FileManager.default
      let name = url.lastPathComponent
      let attributes = try url.resourceValues(forKeys: [
        .isRegularFileKey, .isSymbolicLinkKey, .contentTypeKey, .fileSizeKey,
      ])
      guard attributes.isRegularFile == true, attributes.isSymbolicLink != true,
        !name.isEmpty, !name.contains("/")
      else {
        throw CocoaError(.fileReadUnsupportedScheme)
      }
      _ = try Self.checkedSize(attributes.fileSize)
      let destination = directory.appendingPathComponent(String(index))
      try manager.copyItem(at: url, to: destination)
      let stored = try destination.resourceValues(forKeys: [.fileSizeKey])
      let size = try Self.checkedSize(stored.fileSize)
      let mime = attributes.contentType?.preferredMIMEType ?? "application/octet-stream"
      path = "app:/tmp/picked/\(directory.lastPathComponent)/\(index)"
      suffix = url.pathExtension
      fields = [path, name, mime, String(size)]
    }
  }

  init(directory: URL, parts: [Part]) {
    self.directory = directory
    paths = parts.map { ($0.path, $0.suffix) }
    payload = parts.flatMap(\.fields).joined(separator: "\0")
  }
}
