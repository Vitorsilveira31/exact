import AppKit

/// A large selection takes a while to remove. The main thread waits for it only
/// when the app quits.
func removeMacFiles(_ directory: URL) {
  let removal = DispatchWorkItem { try? FileManager.default.removeItem(at: directory) }
  DispatchQueue.global(qos: .utility).async(execute: removal)
  atexit_b { removal.wait() }
}

@MainActor
final class MacFileDrops {
  private let root: URL
  private var sequence: Int?
  private var preview: LocalLinkTransfer?
  // The last drop while it copies. Its target stays highlighted until the drop
  // arrives or another drag begins.
  private weak var copying: LocalLinkTransfer?
  private var directories: Set<URL> = []
  // The answer for the drag that was asked last.
  private var offer: (number: Int, files: Bool)?

  init(
    root: URL = FileManager.default.temporaryDirectory
      .appendingPathComponent(Bundle.main.bundleIdentifier ?? "exact")
  ) {
    self.root = root
  }

  func close() {
    exit(nil)
    directories.forEach(removeMacFiles)
    directories.removeAll()
  }

  private func discard(_ files: PickedFiles, from host: SessionView) {
    forgetMacFiles(host, files)
    if directories.remove(files.directory) != nil { removeMacFiles(files.directory) }
  }

  /// Another drag owns the targets from here on.
  func begin() {
    copying?.preview?.finish()
    copying = nil
  }

  func exit(_ sender: NSDraggingInfo?) {
    guard sender == nil || sender?.draggingSequenceNumber == sequence else { return }
    let old = preview
    preview = nil
    sequence = nil
    old?.end()?.finish()
  }

  /// Whether the drag holds files, and no folder among the first 200. Each item
  /// reads the disk, so the copy finds a folder further on.
  private func offersFiles(_ sender: NSDraggingInfo) -> Bool {
    let number = sender.draggingSequenceNumber
    if let offer, offer.number == number { return offer.files }
    let board = sender.draggingPasteboard
    let files =
      board.availableType(from: [.fileURL]) != nil
      && board.pasteboardItems?.prefix(200).contains { item in
        let url = item.string(forType: .fileURL).flatMap(URL.init(string:))
        return (try? url?.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true
      } == false
    offer = (number, files)
    return files
  }

  func route(_ sender: NSDraggingInfo, on host: SessionView, commit: Bool) -> Bool? {
    let number = sender.draggingSequenceNumber
    if sequence != number {
      exit(nil)
      begin()
    }
    guard sender.draggingSource == nil, sender.draggingSourceOperationMask.contains(.copy)
    else {
      exit(sender)
      return nil
    }

    let item = preview ?? LocalLinkTransfer(type: "Files", data: "")
    let point = sender.draggingLocation
    guard !commit || flushAppScrollReports(host, beforeDrop: true),
      let window = sender.draggingDestinationWindow, let view = host.activePointerRoot(in: window),
      host.session != nil, let scene = host.snapshot, !item.ended,
      let path = host.dropPath(point, view, scene, item), let receiver = path.receiver,
      offersFiles(sender)
    else {
      exit(sender)
      return nil
    }
    if !commit {
      sequence = number
      preview = item
      item.propose(path, on: host, root: view, scene: scene)
      return true
    }

    // Reading the provider can reenter the app. Pin the receiver before doing so.
    let header = scene.header
    let destination = {
      [weak host, weak view, weak window] () -> (SessionView, Snapshot, DropPath)? in
      guard let host, !host.retired, let view, let window, !item.ended,
        flushAppScrollReports(host, beforeDrop: true),
        host.activePointerRoot(in: window) === view,
        let scene = host.snapshot, scene.header.session == header.session,
        scene.header.generation == header.generation,
        let path = host.dropPath(point, view, scene, item),
        let visit = path.receiver, visit.matches(receiver)
      else { return nil }
      return (host, scene, path)
    }
    let board = sender.draggingPasteboard
    guard
      let urls = board.readObjects(
        forClasses: [NSURL.self], options: [.urlReadingFileURLsOnly: true]) as? [URL],
      !urls.isEmpty, urls.count == board.pasteboardItems?.count,
      urls.allSatisfy({ $0.isFileURL && ["", "localhost"].contains($0.host ?? "") }),
      sender.draggingSourceOperationMask.contains(.copy), destination() != nil
    else {
      exit(sender)
      return false
    }

    // The drag ends before an asynchronous import finishes.
    copying = item
    preview = nil
    sequence = nil
    Task { [root] in
      let files = await Task.detached(priority: .userInitiated) {
        let accessed = urls.filter { $0.startAccessingSecurityScopedResource() }
        defer { for url in accessed { url.stopAccessingSecurityScopedResource() } }
        return try? PickedFiles.copy(urls, under: root)
      }.value
      guard let files, let (host, scene, path) = destination() else {
        if let files { removeMacFiles(files.directory) }
        item.end()?.finish()
        return
      }
      // The session owns the files before the drop action can ask for them.
      if !registerMacFiles(host, files, urls.count) { directories.insert(files.directory) }
      if !item.commit(path, on: host, scene: scene, files: files.payload) || host.retired {
        discard(files, from: host)
      }
    }
    return true
  }
}

extension SessionView {
  override func draggingEnded(_ sender: NSDraggingInfo) {
    exitLocalDrag(sender)
  }
}
