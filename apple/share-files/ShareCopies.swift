import Foundation

/// A request owns one directory. Numbered children keep equal basenames distinct.
final class ShareCopies {
  private let files: ExactAppFiles
  private let reads: [String]
  private var directory: URL?
  private var remaining = 16 << 20
  private var count = 0

  init(_ files: ExactAppFiles, resources: URL) throws {
    self.files = files
    let table = resources.appendingPathComponent("ExactShareReads.json")
    reads = try JSONDecoder().decode([String].self, from: Data(contentsOf: table))
    let parent =
      files.mac.map { URL(fileURLWithPath: $0.temporary) } ?? FileManager.default.temporaryDirectory
    let root = parent.appendingPathComponent(UUID().uuidString)
    try FileManager.default.createDirectory(
      at: root, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o700])
    directory = root
  }

  func capture(_ path: String) throws -> URL {
    // Use the literal UTF-8 components that GrantSet compared at compile time.
    guard let directory, count < 20,
      reads.contains(where: {
        path.utf8.elementsEqual($0.utf8) || path.utf8.starts(with: ($0 + "/").utf8)
      })
    else { throw CocoaError(.fileReadNoPermission) }
    let (file, source, info) = try files.open(path)
    defer { try? file.close() }
    guard info.st_nlink == 1, info.st_size >= 0, info.st_size <= remaining else {
      throw CocoaError(.fileReadCorruptFile)
    }
    let folder = directory.appendingPathComponent(String(count))
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
    var copied = false
    defer { if !copied { try? FileManager.default.removeItem(at: folder) } }
    let url = folder.appendingPathComponent(
      URL(fileURLWithPath: source, isDirectory: false).lastPathComponent)

    // APFS clones the open descriptor atomically even if the author replaces its path.
    var copy = stat()
    guard fclonefileat(file.fileDescriptor, AT_FDCWD, url.path, 0) == 0,
      lstat(url.path, &copy) == 0, copy.st_mode & mode_t(S_IFMT) == mode_t(S_IFREG),
      copy.st_size == info.st_size, chmod(url.path, 0o400) == 0
    else { throw CocoaError(.fileWriteUnknown) }
    remaining -= Int(copy.st_size)
    count += 1
    copied = true
    return url
  }

  func retire() {
    if let directory {
      do {
        try FileManager.default.removeItem(at: directory)
      } catch {
        NSLog("Could not remove temporary share files.")
      }
      self.directory = nil
    }
  }

  deinit { retire() }
}
