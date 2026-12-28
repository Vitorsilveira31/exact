import ExactAppModules
import ExactModules
import Foundation
import PhotosUI
import UIKit
import UniformTypeIdentifiers

@MainActor
final class Presentation {
  var action: (PHPickerViewController) -> Void = { _ in }
  var retire = false
  var dismissed = false
  var completion: (() -> Void)?

  func registerPickedFiles(
    _ directory: URL, paths: [(path: String, suffix: String)], for call: CallContext
  ) {
    precondition(paths.count == 2)
  }

  func present(_ call: CallContext, start: (Presentation, Reply) throws -> () -> Void) async throws
    -> [PhotoAsset]
  {
    try await withCheckedThrowingContinuation { continuation in
      let reply = Reply(continuation)
      do {
        let stop = try start(self, reply)
        if retire {
          stop()
          completion?()
          completion = nil
        }
        Task {
          try? await Task.sleep(for: .seconds(3))
          reply.fail(CancellationError())
        }
      } catch { reply.fail(error) }
    }
  }

  func present(_ picker: PHPickerViewController, animated: Bool, completion: (() -> Void)? = nil) {
    if retire {
      self.completion = { withExtendedLifetime(picker) { completion?() } }
    } else {
      completion?()
      action(picker)
    }
  }
}

@MainActor
final class Reply {
  var pending: CheckedContinuation<[PhotoAsset], Error>?
  init(_ value: CheckedContinuation<[PhotoAsset], Error>) { pending = value }
  func send(_ assets: [PhotoAsset]) {
    pending?.resume(returning: assets)
    pending = nil
  }
  func fail(_ error: Error) {
    pending?.resume(throwing: error)
    pending = nil
  }
}

final class FilePage: NSItemProvider {
  let url: URL
  init(_ url: URL) {
    self.url = url
    super.init()
  }
  required init?(coder: NSCoder) { fatalError() }
  override func hasItemConformingToTypeIdentifier(_ typeIdentifier: String) -> Bool {
    typeIdentifier == (url.pathExtension == "png" ? UTType.image : UTType.movie).identifier
  }
  override func loadFileRepresentation(
    forTypeIdentifier typeIdentifier: String,
    completionHandler: @escaping @Sendable (URL?, Error?) -> Void
  ) -> Progress {
    completionHandler(url, nil)
    return Progress()
  }
}

@main
struct PhotoProbe {
  @MainActor
  static func main() async throws {
    let checks = Checks()
    let module = ExactPhotosModule(context: ExactModuleContext())
    let tmp = FileManager.default.temporaryDirectory
    let photo = tmp.appendingPathComponent(UUID().uuidString + ".png")
    let video = tmp.appendingPathComponent(UUID().uuidString + ".mp4")
    defer {
      try? FileManager.default.removeItem(at: photo)
      try? FileManager.default.removeItem(at: video)
    }
    try Data([1]).write(to: photo)
    try Data([2]).write(to: video)
    func pick(_ id: UInt64, generation: UInt64 = 1) async throws -> [PhotoAsset] {
      let call = CallContext(
        sessionId: 1, generation: generation, owner: 1, requestId: id, origin: .userGesture,
        userActivation: true, foreground: true)
      return try await module.pickMedia(context: call, args: ExactPhotos_PickMediaArgs())
    }
    module.probe.action = { picker in
      if let sheet = picker.presentationController {
        sheet.delegate?.presentationControllerDidDismiss?(sheet)
      }
    }
    do {
      _ = try await pick(1)
      checks.that(false, "swipe")
    } catch { checks.that(error as? ModuleCallError == .cancelled(requestId: 1), "swipe") }
    module.probe.action = { picker in
      (picker.delegate as? ExactPhotosPickerDelegate)?.finish(
        [photo, video].map {
          ExactPhotosSelection(provider: FilePage($0), assetIdentifier: nil)
        })
    }
    let assets = try await pick(2)
    checks.that(assets.map(\.kind) == [.image, .video], "mixed selection")
    for (index, item) in assets.enumerated() {
      let url = tmp.appendingPathComponent(String(item.id.dropFirst(9)))
      checks.that(
        item.path == item.id && item.id.hasPrefix("app:/tmp/")
          && (try? Data(contentsOf: url)) == Data([UInt8(index + 1)]),
        "temporary copy")
    }
    let handle = try FileHandle(forWritingTo: video)
    try handle.truncate(atOffset: 50 * 1024 * 1024 + 1)
    try handle.close()
    do {
      _ = try await pick(3)
      checks.that(false, "size limit")
    } catch ModuleCallError.invalidArgument(field: "fileSize", detail: _) {
      checks.that(true, "size limit")
    }
    try Data([3]).write(to: video)
    let next = try? await pick(4, generation: 2)
    checks.that(next?.count == 2, "new generation")
    module.probe.dismissed = false
    module.probe.retire = true
    _ = try? await pick(5, generation: 2)
    checks.that(module.probe.dismissed, "late presentation")
    module.destroy()
    checks.finish()
  }
}
