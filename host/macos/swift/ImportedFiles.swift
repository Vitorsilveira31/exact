import Foundation

/// A large selection takes a while to remove. The main thread waits for it only
/// when the app quits.
func removeMacFiles(_ directory: URL) {
  let removal = DispatchWorkItem { try? FileManager.default.removeItem(at: directory) }
  DispatchQueue.global(qos: .utility).async(execute: removal)
  atexit_b { removal.wait() }
}

/// The copies that this window's drops and file inputs gave to the app. They last until the
/// app removes them or the window closes.
@MainActor
final class MacImportedFiles {
  /// Where the app's `app:/tmp/` paths resolve on a Mac.
  private let root: URL
  /// The copies that the window still has to remove, the unfinished ones included.
  private var directories: Set<URL> = []

  init(
    root: URL = FileManager.default.temporaryDirectory
      .appendingPathComponent(Bundle.main.bundleIdentifier ?? "exact")
  ) {
    self.root = root
  }

  /// Copies the files off the main thread, because they can be large or on a slow volume.
  func copy(_ urls: [URL]) async throws -> PickedFiles {
    let directory = PickedFiles.directory(under: root)
    directories.insert(directory)
    do {
      return try await Task.detached(priority: .userInitiated) {
        let accessed = urls.filter { $0.startAccessingSecurityScopedResource() }
        defer { for url in accessed { url.stopAccessingSecurityScopedResource() } }
        return try PickedFiles.copy(urls, to: directory)
      }.value
    } catch {
      directories.remove(directory)
      throw error
    }
  }

  /// The session owns the files before the event that names them. `send` returns whether the
  /// session took the event. If it did not, the files go away at once.
  func hand(_ files: PickedFiles, to host: SessionView, send: () -> Bool) {
    if registerPickedFiles(host, files.directory, files.paths) {
      directories.remove(files.directory)
    }
    if send() && !host.retired { return }
    forgetPickedFiles(host, files.directory)
    discard(files)
  }

  func discard(_ files: PickedFiles) {
    directories.remove(files.directory)
    removeMacFiles(files.directory)
  }

  func close() {
    directories.forEach(removeMacFiles)
    directories.removeAll()
  }
}
