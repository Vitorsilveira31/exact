import ExactAppModules
import ExactModules
import Foundation
import UniformTypeIdentifiers
import os

#if os(macOS)
  import AppKit
#else
  import UIKit

  @MainActor private final class Choice: NSObject, UIDocumentPickerDelegate {
    let reply: ExactSDKReply<[URL]>
    init(_ reply: ExactSDKReply<[URL]>) { self.reply = reply }

    func documentPickerWasCancelled(_ controller: UIDocumentPickerViewController) {
      reply.send([])
    }

    func documentPicker(
      _ controller: UIDocumentPickerViewController, didPickDocumentsAt urls: [URL]
    ) {
      reply.send(urls)
    }
  }
#endif

final class DocumentsModule: ExactModule {
  private var chosen: [String: URL] = [:]

  static func contentTypes(_ names: [String]) throws -> [UTType] {
    guard !names.isEmpty else { return [.data] }
    return try names.map { name -> UTType in
      switch name {
      case "*/*": return .data
      case "text/*": return .text
      case "image/*": return .image
      case "audio/*": return .audio
      case "video/*": return .movie
      default:
        let type =
          name.hasPrefix(".")
          ? UTType(filenameExtension: String(name.dropFirst())) : UTType(mimeType: name)
        guard let type, type.conforms(to: .data) else {
          throw ModuleCallError.invalidArgument(
            field: "types", detail: "Use a file extension or MIME type.")
        }
        return type
      }
    }
  }

  func openDocuments(context call: CallContext, args: LocalDocuments_OpenDocumentsArgs)
    async throws -> [ChosenDocument]
  {
    let types = try Self.contentTypes(args.types)
    let start = args.startIn.flatMap { chosen[$0] }?.deletingLastPathComponent()
    let urls: [URL] = try await context.present(call) { owner, reply in
      #if os(macOS)
        let panel = NSOpenPanel()
        panel.directoryURL = start
        panel.allowedContentTypes = types
        panel.allowsMultipleSelection = args.multiple
        panel.beginSheetModal(for: owner) { result in
          reply.send(result == .OK ? panel.urls : [])
        }
        return { panel.cancel(nil) }
      #else
        let picker = UIDocumentPickerViewController(
          forOpeningContentTypes: types, asCopy: false)
        picker.directoryURL = start
        picker.allowsMultipleSelection = args.multiple
        let choice = Choice(reply)
        picker.delegate = choice
        owner.present(picker, animated: true)
        return { [choice] in
          withExtendedLifetime(choice) { picker.dismiss(animated: false) }
        }
      #endif
    }
    return try await accept(urls)
  }

  func accept(_ urls: [URL]) async throws -> [ChosenDocument] {
    var documents: [ChosenDocument] = []
    for url in urls {
      let document = try await coordinated(url) { file in
        let values = try file.resourceValues(forKeys: [
          .isRegularFileKey, .isReadableKey, .isWritableKey, .contentTypeKey, .fileSizeKey,
          .contentModificationDateKey,
        ])
        guard values.isRegularFile == true, values.isReadable == true else {
          throw CocoaError(.fileReadNoPermission)
        }
        return ChosenDocument(
          id: UUID().uuidString, name: file.lastPathComponent,
          mime: values.contentType?.preferredMIMEType ?? "", folder: false,
          access: values.isWritable == true ? "readwrite" : "read",
          size: values.fileSize.map(Int64.init),
          modifiedMs: values.contentModificationDate.map { $0.timeIntervalSince1970 * 1000 })
      }
      documents.append(document)
    }
    try Task.checkCancellation()
    for (document, url) in zip(documents, urls) { chosen[document.id] = url }
    return documents
  }

  private func file(_ id: String) throws -> URL {
    guard let url = chosen[id] else { throw CocoaError(.fileReadNoPermission) }
    return url
  }

  func readText(context: CallContext, args: LocalDocuments_ReadTextArgs) async throws -> String {
    let url = try file(args.id)
    return try await coordinated(url) { file in
      let handle = try openFile(file, O_RDONLY)
      defer { try? handle.close() }
      let limit = 16 << 20
      var data = Data()
      while let chunk = try handle.read(upToCount: 65536), !chunk.isEmpty {
        guard data.count + chunk.count <= limit else { throw CocoaError(.fileReadTooLarge) }
        data.append(chunk)
      }
      guard let text = String(data: data, encoding: .utf8) else {
        throw CocoaError(.fileReadInapplicableStringEncoding)
      }
      return text
    }
  }

  func writeText(context: CallContext, args: LocalDocuments_WriteTextArgs) async throws -> Bool {
    let url = try file(args.id)
    return try await coordinated(url, writing: true) { file in
      let handle = try openFile(file, O_WRONLY)
      try handle.truncate(atOffset: 0)
      try handle.write(contentsOf: Data(args.text.utf8))
      try handle.close()
      return true
    }
  }
}

// Never create a missing file or follow a replacement link when access has gone.
private func openFile(_ url: URL, _ flags: Int32) throws -> FileHandle {
  let fd = open(url.path, flags | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)
  guard fd >= 0 else { throw POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO) }
  let handle = FileHandle(fileDescriptor: fd, closeOnDealloc: true)
  var info = stat()
  guard fstat(fd, &info) == 0, info.st_mode & S_IFMT == S_IFREG else {
    throw CocoaError(.fileReadUnsupportedScheme)
  }
  return handle
}

private func coordinated<T: Sendable>(
  _ url: URL, writing: Bool = false, _ work: @escaping @Sendable (URL) throws -> T
) async throws -> T {
  let scoped = url.startAccessingSecurityScopedResource()
  defer { if scoped { url.stopAccessingSecurityScopedResource() } }
  // Serialize submission with cancellation. A write that has started must finish.
  let request = OSAllocatedUnfairLock(uncheckedState: NSFileCoordinator())
  let result: Result<T, Error> = await withTaskCancellationHandler {
    await withCheckedContinuation { reply in
      request.withLock { coordinator in
        guard !Task.isCancelled else {
          reply.resume(returning: .failure(CancellationError()))
          return
        }
        let intent =
          writing
          ? NSFileAccessIntent.writingIntent(with: url, options: [])
          : NSFileAccessIntent.readingIntent(with: url, options: [])
        coordinator.coordinate(with: [intent], queue: OperationQueue()) { error in
          reply.resume(
            returning: Result {
              if let error { throw error }
              return try work(intent.url)
            })
        }
      }
    }
  } onCancel: {
    if !writing { request.withLock { $0.cancel() } }
  }
  if !writing { try Task.checkCancellation() }
  return try result.get()
}
