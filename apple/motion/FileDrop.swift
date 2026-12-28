import UIKit
import UniformTypeIdentifiers
import os

@MainActor final class FileDrop {
  private static let key = NSObject()
  fileprivate static let address = UnsafeRawPointer(Unmanaged.passUnretained(key).toOpaque())
  let item = LocalLinkTransfer(type: "Files", data: "")
  let directory = PickedFiles.directory(under: FileManager.default.temporaryDirectory)
  private var parts: [PickedFiles.Part?] = []
  private var pending = 0
  weak var host: SessionView?

  static func transfer(_ session: UIDropSession) -> FileDrop? {
    guard
      session.localDragSession == nil
        || session.items.allSatisfy({
          $0.itemProvider.preferredPresentationStyle == .attachment && $0.localObject == nil
        })
    else { return nil }
    let previous = objc_getAssociatedObject(session, address) as? FileDrop
    // UIKit ends the interaction before providers finish. The copy owns the preview now.
    if let previous, !previous.parts.isEmpty || previous.item.ended { return nil }
    guard !session.items.isEmpty, session.items.allSatisfy({ representation($0) != nil })
    else {
      previous?.item.end()?.finish()
      return nil
    }
    if let previous { return previous }
    let drop = FileDrop()
    objc_setAssociatedObject(session, address, drop, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return drop
  }

  private static func representation(_ item: UIDragItem) -> String? {
    let provider = item.itemProvider
    let types = provider.registeredTypeIdentifiers.compactMap { UTType($0) }
    if types.contains(.fileURL) { return UTType.fileURL.identifier }
    guard !types.contains(where: { $0.conforms(to: .url) }),
      let file = types.first(where: { $0.conforms(to: .data) })
    else { return nil }
    // UIKit can synthesize a file from an inline text or HTML selection.
    if types.contains(where: { $0.conforms(to: .text) }) {
      guard provider.preferredPresentationStyle != .inline,
        provider.preferredPresentationStyle == .attachment
          || !provider.registeredTypeIdentifiers(fileOptions: .openInPlace).isEmpty
          || provider.suggestedName.map({ !($0 as NSString).pathExtension.isEmpty }) == true
      else { return nil }
    }
    return file.identifier
  }

  static func offers(_ items: [UIDragItem], to filter: FileDropFilter) -> Bool {
    items.allSatisfy { item in
      guard let id = representation(item) else { return false }
      let name = item.itemProvider.suggestedName
      let suffix = name.map { ($0 as NSString).pathExtension } ?? ""
      return filter.accepts(name: suffix.isEmpty ? nil : name) {
        UTType(filenameExtension: suffix)?.preferredMIMEType
          ?? (id == UTType.fileURL.identifier ? nil : UTType(id)?.preferredMIMEType)
      }
    }
  }

  func load(
    _ items: [UIDragItem], filter: FileDropFilter,
    deliver: @escaping @MainActor (PickedFiles) -> Bool
  ) {
    pending = items.count
    parts = Array(repeating: nil, count: pending)
    let directory = directory
    // UIKit grants access during performDrop. Each URL lasts only through its callback.
    for (index, drag) in items.enumerated() {
      guard let type = Self.representation(drag) else {
        received(nil, index, deliver)
        continue
      }
      let fileURL = type == UTType.fileURL.identifier
      let answered = OSAllocatedUnfairLock(initialState: false)
      let copy: @Sendable (URL?) -> Void = { url in
        let duplicate = answered.withLock { seen in
          defer { seen = true }
          return seen
        }
        guard !duplicate else { return }
        let part = try? url.map { source in
          guard source.isFileURL, ["", "localhost"].contains(source.host ?? "") else {
            throw CocoaError(.fileReadUnsupportedScheme)
          }
          let scoped = fileURL && source.startAccessingSecurityScopedResource()
          defer { if scoped { source.stopAccessingSecurityScopedResource() } }
          guard filter.accepts(source, hovering: false) else {
            throw CocoaError(.fileReadUnsupportedScheme)
          }
          try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
          return try PickedFiles.Part(source, at: index, in: directory)
        }
        DispatchQueue.main.async { self.received(part, index, deliver) }
      }
      if fileURL {
        drag.itemProvider.loadObject(ofClass: NSURL.self) { value, _ in copy(value as? URL) }
      } else {
        drag.itemProvider.loadFileRepresentation(forTypeIdentifier: type) { url, _ in copy(url) }
      }
    }
  }

  private func detach() {
    if let host, objc_getAssociatedObject(host, Self.address) as? FileDrop === self {
      objc_setAssociatedObject(host, Self.address, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
  }

  private func received(
    _ part: PickedFiles.Part?, _ index: Int, _ deliver: (PickedFiles) -> Bool
  ) {
    parts[index] = part
    pending -= 1
    guard pending == 0 else { return }
    let files = parts.compactMap { $0 }
    if files.count == parts.count, deliver(PickedFiles(directory: directory, parts: files)) {
      detach()
      return
    }
    Task {
      await Task.detached { [directory] in try? FileManager.default.removeItem(at: directory) }
        .value
      detach()
      if !item.ended { item.end()?.finish() }
    }
  }
}

@MainActor func finishCopyPreview(_ host: SessionView) {
  guard let copying = objc_getAssociatedObject(host, FileDrop.address) as? FileDrop else { return }
  objc_setAssociatedObject(host, FileDrop.address, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  copying.item.preview?.finish()
}

@MainActor func fileItem(_ host: SessionView, _ session: UIDropSession) -> LocalLinkTransfer? {
  FileDrop.transfer(session)?.item
}

@MainActor func acceptsFiles(
  _ host: SessionView, _ session: UIDropSession, _ path: DropPath, _ scene: Snapshot
) -> Bool {
  guard let visit = path.receiver, let filter = FileDropFilter(visit.row, in: scene) else {
    return false
  }
  return FileDrop.offers(session.items, to: filter)
}

@MainActor func importFiles(
  _ host: SessionView, _ session: UIDropSession, _ item: LocalLinkTransfer, _ path: DropPath,
  _ scene: Snapshot
) {
  guard let visit = path.receiver, let view = host.views[visit.row.node], let window = view.window,
    let filter = FileDropFilter(visit.row, in: scene),
    let drop = FileDrop.transfer(session), drop.item === item
  else {
    item.end()?.finish()
    return
  }
  finishCopyPreview(host)
  if item.preview != nil {
    drop.host = host
    objc_setAssociatedObject(host, FileDrop.address, drop, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
  let header = scene.header
  drop.load(session.items, filter: filter) { [weak host, weak view, weak window] files in
    let id = visit.row.node
    guard let host, let view, let window, view.window === window, host.views[id] === view,
      let current = host.snapshot, header.session == current.header.session,
      header.generation == current.header.generation
    else { return false }
    // A drop target need not be pressable. Recheck its policy at the release coordinates.
    var live = DropPath()
    live.include(id, current, item, client: visit.client) { visit.offset }
    guard let receiver = live.receiver, receiver.matches(visit),
      FileDropFilter(receiver.row, in: current)?.types == filter.types
    else { return false }
    // The action can read the selection immediately. Only a reader keeps it afterwards.
    let retained = registerPickedFiles(host, files.directory, files.paths)
    if item.commit(live, on: host, scene: current, files: files.payload) { return retained }
    forgetPickedFiles(host, files.directory)
    return false
  }
}
