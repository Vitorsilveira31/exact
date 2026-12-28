import Foundation
import UniformTypeIdentifiers

struct PastedFile: Sendable {
  let path: String
  let name: String
  let type: String
  let size: Int

  static func payload(_ files: [Self], _ text: String) -> String {
    var result = ""
    for file in files {
      result += "\(file.path)\0\(file.name)\0\(file.type)\0\(file.size)\0"
    }
    return result + "\0" + text
  }
}

/// The copies of one paste. `app:/tmp/` names `root`.
struct PastedFiles: Sendable {
  let directory: URL

  init(under root: URL) {
    directory = root.appendingPathComponent("picked").appendingPathComponent(UUID().uuidString)
  }

  /// Returns the metadata of the file that `write` makes. `name` gets the extension `ending`
  /// if it has another or none.
  func add(
    _ index: Int, _ name: String, ending: String = "", _ write: (URL) throws -> Void
  ) throws -> PastedFile {
    // An app path holds no escape, separator or line break.
    var name = (name as NSString).lastPathComponent
      .components(separatedBy: CharacterSet(charactersIn: "%\\").union(.newlines))
      .joined(separator: "_")
    if ["", ".", "..", "/"].contains(name) { name = "file" }
    if !ending.isEmpty && (name as NSString).pathExtension != ending { name += ".\(ending)" }
    let folder = directory.appendingPathComponent(String(index))
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let url = folder.appendingPathComponent(name)
    try write(url)
    let values = try url.resourceValues(forKeys: [
      .isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey, .contentTypeKey,
    ])
    guard values.isRegularFile == true, values.isSymbolicLink != true,
      let size = values.fileSize, (0..<(1 << 53)).contains(size)
    else { throw CocoaError(.fileReadCorruptFile) }
    return PastedFile(
      path: "app:/tmp/picked/\(directory.lastPathComponent)/\(index)/\(name)", name: name,
      type: values.contentType?.preferredMIMEType ?? "application/octet-stream", size: size)
  }
}

/// Reports one editor's pastes to its field in the order the reader made them.
@MainActor final class PasteOrder {
  private let queue = DispatchQueue(label: "exact.paste", qos: .userInitiated)
  private var waiting = 0

  /// `copy` runs off the main thread. `report` gets the records, or nil when a copy failed, and
  /// returns whether the app took them.
  func send(
    _ files: PastedFiles? = nil, _ copy: @escaping @Sendable () throws -> [PastedFile] = { [] },
    report: @escaping @MainActor ([PastedFile]?) -> Bool
  ) {
    if files == nil && waiting == 0 {
      _ = report([])
      return
    }
    waiting += 1
    queue.async { [weak self] in
      let paths = try? copy()
      DispatchQueue.main.async {
        self?.waiting -= 1
        if !report(paths), let files { try? FileManager.default.removeItem(at: files.directory) }
      }
    }
  }
}

/// The session owns the copies before the event that names them, so the handler can pass them to
/// a module. `post` returns whether the session took the event.
@MainActor func hand(
  _ paths: [PastedFile], of files: PastedFiles, to host: SessionView, post: () -> Bool
) -> Bool {
  guard !paths.isEmpty else { return post() }
  registerPickedFiles(
    host, files.directory, paths.map { ($0.path, ($0.name as NSString).pathExtension) })
  if post() { return true }
  forgetPickedFiles(host, files.directory)
  return false
}

/// A browser adds an image's address to the image as text.
func pastesAddress(_ address: URL?, as text: String) -> Bool {
  guard let address, let readable = URL(string: text) else { return false }
  func normalized(_ url: URL) -> String {
    url.absoluteString.replacing(#/%[0-9a-fA-F]{2}/#) { $0.output.uppercased() }
  }
  return normalized(address) == normalized(readable)
}
