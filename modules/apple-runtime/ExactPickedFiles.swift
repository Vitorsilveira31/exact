import ExactModules
import Foundation
import ObjectiveC

// Registration belongs to the session, even when two windows share a container.
extension ExactSDKHost {
  private static let pickedKey = NSObject()

  // All paths from one selection share its directory until the last removal or session close.
  fileprivate final class Selection {
    let directory: URL
    let app: ExactAppFiles
    let remove: (URL) -> Void

    init(_ directory: URL, _ remove: @escaping (URL) -> Void) {
      self.directory = directory
      self.remove = remove
      let tmp = directory.deletingLastPathComponent().deletingLastPathComponent()
      let base = tmp.deletingLastPathComponent().path
      #if os(macOS)
        app = ExactAppFiles(home: base, mac: (tmp.lastPathComponent, base))
      #else
        app = ExactAppFiles(home: base, mac: nil)
      #endif
    }

    deinit { remove(directory) }
  }

  @MainActor fileprivate final class Selections {
    var arguments: [UInt64: Data] = [:]
    var files: [String: (selection: Selection, name: String)] = [:]
  }

  fileprivate var selections: Selections {
    let key = UnsafeRawPointer(Unmanaged.passUnretained(Self.pickedKey).toOpaque())
    if let selections = objc_getAssociatedObject(self, key) as? Selections { return selections }
    let selections = Selections()
    objc_setAssociatedObject(self, key, selections, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return selections
  }

  // Keep the original arguments only while the call runs. Inspect them only on release.
  @_spi(Picker) public func pickedFileArguments(_ bytes: Data?, for call: CallContext) {
    selections.arguments[call.requestId] = bytes
  }

  @_spi(Picker) public func registerPickedFiles(
    _ directory: URL, paths: [(path: String, suffix: String)],
    remove: @escaping (URL) -> Void = { try? FileManager.default.removeItem(at: $0) }
  ) {
    guard !paths.isEmpty else { return }
    let selection = Selection(directory, remove)
    let selections = self.selections
    for (path, suffix) in paths {
      let safe =
        (1...32).contains(suffix.utf8.count)
        && suffix.allSatisfy { $0.isASCII && ($0.isLetter || $0.isNumber) }
      selections.files[path] = (selection, safe ? "file.\(suffix)" : "file")
    }
  }

  @_spi(Picker) public func forgetPickedFiles(_ directory: URL) {
    let selections = self.selections
    selections.files = selections.files.filter { $0.value.selection.directory != directory }
  }
}

@MainActor func closePickedFiles(_ host: ExactSDKHost) {
  host.selections.arguments.removeAll()
  host.selections.files.removeAll()
}

extension ExactModuleContext {
  @_spi(Picker) public func registerPickedFiles(
    _ directory: URL, paths: [(path: String, suffix: String)], for call: CallContext
  ) throws {
    try sdk(call).registerPickedFiles(directory, paths: paths)
  }

  private func picked(_ path: String, _ call: CallContext) throws -> (
    app: ExactAppFiles, name: String
  ) {
    let host = try sdk(call, grant: "fs.read")
    guard let files = host.selections.files[path] else { throw CocoaError(.fileReadNoSuchFile) }
    return (files.selection.app, files.name)
  }

  nonisolated public func readFile(_ path: String, for call: CallContext) async throws -> Data {
    let bytes: Data
    if path.hasPrefix("app:/tmp/picked/") {
      let app = try await picked(path, call).app
      do {
        bytes = try app.open(path).file.readToEnd() ?? Data()
      } catch {
        throw CocoaError(.fileReadNoSuchFile)
      }
    } else {
      bytes = try await files(call, "fs.read").readFile(path)
    }
    _ = try await sdk(call, grant: "fs.read")
    return bytes
  }

  nonisolated public func removeFile(_ path: String, for call: CallContext) async throws {
    guard path.hasPrefix("app:/tmp/picked/") else {
      return try await files(call, "fs.write").removeFile(path)
    }
    try await discard(path, call, "fs.write")
  }

  /// Discard a selection copy passed to this call. Existing private reads can finish.
  nonisolated public func releasePickedFile(_ path: String, for call: CallContext) async throws {
    func received(_ value: Any) -> Bool {
      if let string = value as? String { return string == path }
      if let list = value as? [Any] { return list.contains(where: received) }
      if let record = value as? [String: Any] { return record.values.contains(where: received) }
      return false
    }
    let arguments = try await sdk(call, grant: "fs.read").selections.arguments[call.requestId]
    guard path.hasPrefix("app:/tmp/picked/"), let bytes = arguments,
      let args = try? JSONSerialization.jsonObject(with: bytes), received(args)
    else { throw CocoaError(.fileReadNoSuchFile) }
    try await discard(path, call, "fs.read")
  }

  private func discard(_ path: String, _ call: CallContext, _ grant: String) async throws {
    let selections = try sdk(call, grant: grant).selections
    guard let app = selections.files[path]?.selection.app else {
      throw CocoaError(.fileReadNoSuchFile)
    }
    try await removePick(app, path)
    // Unlink succeeded even if the call retired during removal.
    selections.files[path] = nil
    _ = try sdk(call, grant: grant)
  }

  nonisolated private func removePick(_ app: ExactAppFiles, _ path: String) async throws {
    guard let opened = try? app.open(path), unlink(opened.path) == 0 else {
      throw CocoaError(.fileReadNoSuchFile)
    }
  }

  /// The URL remains valid until the operation finishes, including cancellation cleanup.
  nonisolated public func withFile<Value: Sendable>(
    _ path: String, for call: CallContext, _ operation: @Sendable (URL) async throws -> Value
  ) async throws -> Value {
    let (app, name) = try await picked(path, call)
    guard let source = try? app.open(path).file else { throw CocoaError(.fileReadNoSuchFile) }
    let manager = FileManager.default
    let folder = manager.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    let url = folder.appendingPathComponent(name)
    do {
      try manager.createDirectory(
        at: folder, withIntermediateDirectories: false,
        attributes: [.posixPermissions: 0o700])
    } catch {
      throw CocoaError(.fileWriteUnknown)
    }
    defer { try? manager.removeItem(at: folder) }
    let fd = source.fileDescriptor
    try withExtendedLifetime(source) {
      if fclonefileat(fd, AT_FDCWD, url.path, 0) != 0 {
        let output = Darwin.open(url.path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0o400)
        guard output >= 0 else { throw CocoaError(.fileWriteUnknown) }
        defer { Darwin.close(output) }
        guard fcopyfile(fd, output, nil, copyfile_flags_t(COPYFILE_DATA)) == 0 else {
          throw CocoaError(.fileWriteUnknown)
        }
      }
    }
    guard chmod(url.path, 0o400) == 0 else { throw CocoaError(.fileWriteUnknown) }
    _ = try await sdk(call, grant: "fs.read")
    let result = try await operation(url)
    try Task.checkCancellation()
    _ = try await sdk(call, grant: "fs.read")
    return result
  }
}
