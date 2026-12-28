import AppKit
import Foundation

struct CallContext {}
struct LocalDocuments_ReadTextArgs { let id: String }
struct LocalDocuments_WriteTextArgs { let id: String, text: String }
struct LocalDocuments_OpenDocumentsArgs { let startIn: String?, types: [String], multiple: Bool }
struct ChosenDocument {
  let id: String, name: String, mime: String, folder: Bool, access: String, size: Int64?,
    modifiedMs: Double?
}
enum ModuleCallError: Error { case invalidArgument(field: String, detail: String) }
@MainActor class ExactModule {
  let context = Presentation()
}
@MainActor struct Presentation {
  func present(_ call: CallContext, start: (NSWindow, Reply) -> () -> Void) async throws -> [URL] {
    []
  }
}
struct Reply { func send(_ urls: [URL]) {} }

private final class Presenter: NSObject, NSFilePresenter {
  let presentedItemURL: URL?
  let presentedItemOperationQueue = OperationQueue()
  let beforeRead: @Sendable () -> Void

  init(_ url: URL, beforeRead: @escaping @Sendable () -> Void) {
    presentedItemURL = url
    self.beforeRead = beforeRead
  }

  func relinquishPresentedItem(
    toReader reader: @escaping @Sendable ((@Sendable () -> Void)?) -> Void
  ) {
    beforeRead()
    reader(nil)
  }
}

@main struct Test {
  @MainActor static func main() async throws {
    let files = FileManager.default
    let folder = files.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    try files.createDirectory(at: folder, withIntermediateDirectories: false)
    defer { try? files.removeItem(at: folder) }
    let url = folder.appendingPathComponent("draft.txt")
    try Data("first draft".utf8).write(to: url)
    let module = DocumentsModule()
    let call = CallContext()
    let picks = try await module.accept([url])
    let id = picks[0].id
    precondition(!id.contains(url.path) && picks[0].access == "readwrite")
    let before = try await module.readText(context: call, args: .init(id: id))
    precondition(before == "first draft")
    for metadata in [false, true] {
      let pending = Task {
        if metadata {
          _ = try await module.accept([url])
        } else {
          _ = try await module.readText(context: call, args: .init(id: id))
        }
      }
      let release = DispatchSemaphore(value: 0)
      let blocker = Presenter(url) {
        pending.cancel()
        precondition(
          release.wait(timeout: .now() + 15) == .success, "Cancellation waited for the presenter")
      }
      NSFileCoordinator.addFilePresenter(blocker)
      defer { NSFileCoordinator.removeFilePresenter(blocker) }
      do {
        try await pending.value
        preconditionFailure("Delivered a cancelled read")
      } catch is CancellationError {}
      release.signal()
    }
    let other = try? await DocumentsModule().readText(context: call, args: .init(id: id))
    precondition(other == nil)
    let types = try DocumentsModule.contentTypes([])
    precondition(types == [.data])
    let custom = try DocumentsModule.contentTypes([".xyz", "text/x-custom"])
    precondition(custom.count == 2 && custom.allSatisfy { $0.conforms(to: .data) })
    do {
      _ = try await module.openDocuments(
        context: call, args: .init(startIn: nil, types: ["."], multiple: false))
      preconditionFailure("Accepted an empty extension")
    } catch ModuleCallError.invalidArgument(field: "types", detail: _) {}
    let cancelled = try await module.openDocuments(
      context: call, args: .init(startIn: id, types: ["text/*"], multiple: false))
    precondition(cancelled.isEmpty)
    let handle = try FileHandle(forReadingFrom: url)
    defer { try? handle.close() }
    let edit = LocalDocuments_WriteTextArgs(id: id, text: "é")
    let saved = try await module.writeText(context: call, args: edit)
    let after = try handle.readToEnd()
    precondition(saved && after == Data("é".utf8))
    try files.setAttributes([.posixPermissions: 0], ofItemAtPath: url.path)
    let denied = try? await module.readText(context: call, args: .init(id: id))
    let refused = try? await module.writeText(context: call, args: edit)
    try files.setAttributes([.posixPermissions: 0o600], ofItemAtPath: url.path)
    precondition(denied == nil && refused == nil)
    let limit = 16 << 20
    try Data(repeating: 65, count: limit).write(to: url)
    let full = try await module.readText(context: call, args: .init(id: id))
    precondition(full.utf8.count == limit)
    try Data(repeating: 65, count: limit + 1).write(to: url)
    do {
      _ = try await module.readText(context: call, args: .init(id: id))
      preconditionFailure("Read more than 16 MiB")
    } catch CocoaError.fileReadTooLarge {}
    try Data([0xff]).write(to: url)
    let invalid = try? await module.readText(context: call, args: .init(id: id))
    precondition(invalid == nil)
    try files.removeItem(at: url)
    let gone = try? await module.writeText(context: call, args: edit)
    precondition(gone == nil && !files.fileExists(atPath: url.path))
    let otherFile = folder.appendingPathComponent("other.txt")
    try Data().write(to: otherFile)
    try files.createSymbolicLink(at: url, withDestinationURL: otherFile)
    let redirected = try? await module.writeText(context: call, args: edit)
    let bytes = try Data(contentsOf: otherFile)
    precondition(redirected == nil && bytes.isEmpty)
  }
}
