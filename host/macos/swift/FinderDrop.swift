import AppKit

@MainActor
final class MacFileDrops {
  private var sequence: Int?
  private var preview: LocalLinkTransfer?
  // The last drop while it copies. Its target stays highlighted until the drop
  // arrives or another drag begins.
  private weak var copying: LocalLinkTransfer?
  // The answer for the drag that was asked last.
  private var offer: (number: Int, files: Bool)?

  func close() { exit(nil) }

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
    Task { [imports = host.importedFiles] in
      let files = try? await imports.copy(urls)
      guard let files, let (host, scene, path) = destination() else {
        if let files { imports.discard(files) }
        item.end()?.finish()
        return
      }
      imports.hand(files, urls.count, to: host) {
        item.commit(path, on: host, scene: scene, files: files.payload)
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
