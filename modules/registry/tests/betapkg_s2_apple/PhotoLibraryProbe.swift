import ExactAppModules
import ExactModules
import Foundation
import ImageIO
import Photos
import UIKit

/// PhotoKit's answer to a read, or the one that a check supplies.
struct PhotoReads {
  typealias Answer =
    @Sendable (Data?, String?, CGImagePropertyOrientation, [AnyHashable: Any]?) -> Void
  struct Supplied {
    var data: Data?
    var info: [AnyHashable: Any]?
    /// Ends the call after the answer, or in place of an answer that has no data.
    var cancels = false
  }
  nonisolated(unsafe) static var supplied: Supplied?

  func requestImageDataAndOrientation(
    for asset: PHAsset, options: PHImageRequestOptions?, resultHandler: @escaping Answer
  ) -> PHImageRequestID {
    if let supplied = Self.supplied {
      if supplied.data != nil || !supplied.cancels {
        resultHandler(supplied.data, "public.jpeg", .up, supplied.info)
      }
      if supplied.cancels { withUnsafeCurrentTask { $0?.cancel() } }
      return PHInvalidImageRequestID
    }
    return PHImageManager.default().requestImageDataAndOrientation(
      for: asset, options: options, resultHandler: resultHandler)
  }
}

@main
struct PhotoLibraryProbe {
  @MainActor
  static func main() async throws {
    let checks = Checks()
    let module = ExactPhotosModule(context: ExactModuleContext())
    let host = ExactSDKHost()
    let call = context()
    host.begin(call) { true }
    host.bind(module.context, call, grants: ["photos.library", "fs.read"])
    func query(after: Double? = nil, before: Double? = nil, limit: Int64? = nil) async throws
      -> PhotoLibrary
    {
      try await module.queryLibrary(
        context: call,
        args: ExactPhotos_QueryLibraryArgs(takenAfter: after, takenBefore: before, limit: limit))
    }
    func refusal(_ id: String) async -> String {
      do {
        _ = try await module.openPhoto(context: call, args: ExactPhotos_OpenPhotoArgs(id: id))
        return "opened"
      } catch ModuleCallError.custom(let code, _) {
        return code
      } catch ModuleCallError.cancelled(let id) where id == call.requestId {
        return "Cancelled"
      } catch { return "\(error)" }
    }
    // Runs share a device, and each starts in another second.
    let base = Date().timeIntervalSince1970.rounded(.down) * 1000 - 1e12
    if PHPhotoLibrary.authorizationStatus(for: .readWrite) == .denied {
      let refused = try await query(after: base, before: base + 1000)
      checks.that(refused.status == .denied && refused.photos.isEmpty, "a refusal is an answer")
      checks.that(await refusal("missing") == "PermissionDenied", "a refusal opens nothing")
      checks.finish()
    }
    let format = UIGraphicsImageRendererFormat()
    format.scale = 1
    let canvas = CGRect(x: 0, y: 0, width: 3000, height: 2000)
    let image = UIGraphicsImageRenderer(size: canvas.size, format: format).image {
      UIColor.red.setFill()
      $0.fill(canvas)
    }.cgImage!
    func file(_ type: String) -> Data {
      let data = NSMutableData()
      let file = CGImageDestinationCreateWithData(data, type as CFString, 1, nil)!
      let place =
        [kCGImagePropertyGPSLatitude: 51.5, kCGImagePropertyGPSLatitudeRef: "N"] as [CFString: Any]
      CGImageDestinationAddImage(
        file, image, [kCGImagePropertyGPSDictionary: place] as CFDictionary)
      CGImageDestinationFinalize(file)
      return data as Data
    }
    let picture = file("public.jpeg")
    // Readers ignore the bytes after the end of a JPEG image.
    let large = picture + Data(count: 50 * 1024 * 1024)
    let files: [(Double, Data)] = [
      (100, picture), (0, picture), (200, picture), (-1e11, file("public.tiff")),
      (100 - 1e11, large),
    ]
    try await PHPhotoLibrary.shared().performChanges {
      for (offset, data) in files {
        let request = PHAssetCreationRequest.forAsset()
        request.addResource(with: .photo, data: data, options: nil)
        request.creationDate = Date(timeIntervalSince1970: (base + offset) / 1000)
      }
    }
    let unbounded = try await query()
    checks.that(!unbounded.photos.isEmpty, "a query without date bounds")
    if unbounded.status == .limited {
      checks.that(unbounded.photos.allSatisfy { $0.takenAt == nil }, "missing capture time")
      checks.that(await refusal(unbounded.photos[0].id) == "opened", "open a shared photo")
      host.close()
      checks.finish()
    }
    let all = try await query(after: base, before: base + 1000)
    checks.that(all.status == .granted, "full access")
    let offsets = all.photos.map { (($0.takenAt ?? 0) - base).rounded() }
    checks.that(offsets == [200, 100, 0], "newest first with capture times: \(offsets)")
    let middle = try await query(after: base + 100, before: base + 200)
    checks.that(
      middle.photos == [all.photos[1]], "the first bound is included and the second is not")
    let one = try await query(after: base, before: base + 1000, limit: 1)
    checks.that(one.photos == [all.photos[0]], "the limit keeps the newest")
    let none = try await query(after: base + 300, before: base + 1000)
    checks.that(none.status == .granted && none.photos.isEmpty, "an empty answer has access")

    let opened = try await module.openPhoto(
      context: call, args: ExactPhotos_OpenPhotoArgs(id: all.photos[0].id))
    let file = FileManager.default.temporaryDirectory
      .appendingPathComponent(String(opened.id.dropFirst("app:/tmp/".count)))
    let bytes = try? await module.context.readFile(opened.id, for: call)
    let size = bytes.flatMap { UIImage(data: $0)?.size }
    checks.that(
      opened.id.hasPrefix("app:/tmp/picked/") && opened.path == opened.id && opened.kind == .image
        && size == canvas.size, "a session copy of the chosen photo")
    let source = bytes.flatMap { CGImageSourceCreateWithData($0 as CFData, nil) }
    let facts = source.flatMap {
      CGImageSourceCopyPropertiesAtIndex($0, 0, nil) as? [CFString: Any]
    }
    checks.that(facts?[kCGImagePropertyGPSDictionary] != nil, "the copy keeps the location")
    checks.that(await refusal("missing") == "NotFound", "an unknown photo is not found")

    let folders = { try FileManager.default.contentsOfDirectory(atPath: module.directory.path) }
    let before = try folders()
    let others = try await query(after: base - 1e11, before: base + 1000 - 1e11).photos.map(\.id)
    checks.that(await refusal(others[1]) == "Unsupported", "a TIFF file is not supported")
    checks.that(await refusal(others[0]) == "TooLarge", "a file above 50 MiB is too large")

    let chosen = all.photos[1].id
    func answer(_ data: Data?, _ info: [AnyHashable: Any]? = nil) async -> String {
      PhotoReads.supplied = PhotoReads.Supplied(data: data, info: info)
      defer { PhotoReads.supplied = nil }
      return await refusal(chosen)
    }
    checks.that(await answer(Data()) == "Unsupported", "an empty file is not supported")
    let codes: [(PHPhotosError.Code, String)] = [
      (.identifierNotFound, "NotFound"), (.missingResource, "NotFound"),
      (.networkAccessRequired, "Unavailable"), (.networkError, "Unavailable"),
      (.accessRestricted, "PermissionDenied"), (.accessUserDenied, "PermissionDenied"),
      (.userCancelled, "Cancelled"),
    ]
    for (code, name) in codes {
      let said = await answer(nil, [PHImageErrorKey: PHPhotosError(code)])
      checks.that(said == name, "PhotoKit's error \(code.rawValue) is \(name): \(said)")
    }
    let other = NSError(domain: "Library", code: 1)
    checks.that(
      await answer(nil, [PHImageErrorKey: other]) == "\(other)", "another error keeps its text")
    checks.that(
      await answer(nil, [PHImageCancelledKey: true]) == "Cancelled", "PhotoKit ended the read")

    let stopped = Task { await refusal(chosen) }
    stopped.cancel()
    checks.that(await stopped.value == "Cancelled", "a call cancelled before the read")
    for (data, label) in [(nil, "during"), (picture, "after"), (Data(), "after an empty")] {
      PhotoReads.supplied = PhotoReads.Supplied(data: data, cancels: true)
      let said = await Task { await refusal(chosen) }.value
      checks.that(said == "Cancelled", "a call cancelled \(label) read: \(said)")
    }
    PhotoReads.supplied = nil
    let search = Task { try await query() }
    search.cancel()
    checks.that(
      await search.result.failure as? ModuleCallError == .cancelled(requestId: call.requestId),
      "a cancelled query")
    checks.that(try folders() == before, "a refused or cancelled call leaves no copy")
    host.close()
    checks.that(
      !FileManager.default.fileExists(atPath: file.deletingLastPathComponent().path),
      "session cleanup")
    checks.finish()
  }
}

extension Result {
  fileprivate var failure: Failure? {
    if case .failure(let error) = self { error } else { nil }
  }
}
