@_spi(Picker) import ExactAppModules
import ExactModules
import Foundation
import Photos
import UniformTypeIdentifiers

extension ExactPhotosModule {
  func queryLibrary(context call: CallContext, args: ExactPhotos_QueryLibraryArgs) async throws
    -> PhotoLibrary
  {
    var access = PHPhotoLibrary.authorizationStatus(for: .readWrite)
    if access == .notDetermined {
      access = await PHPhotoLibrary.requestAuthorization(for: .readWrite)
    }
    let readable = access == .authorized || access == .limited
    let photos = readable ? await findPhotos(args) : []
    guard !Task.isCancelled else { throw ModuleCallError.cancelled(requestId: call.requestId) }
    switch access {
    case .authorized: return PhotoLibrary(status: .granted, photos: photos)
    case .limited: return PhotoLibrary(status: .limited, photos: photos)
    default: return PhotoLibrary(status: .denied, photos: [])
    }
  }

  func openPhoto(context call: CallContext, args: ExactPhotos_OpenPhotoArgs) async throws
    -> PhotoAsset
  {
    let access = PHPhotoLibrary.authorizationStatus(for: .readWrite)
    guard access == .authorized || access == .limited else {
      throw noAccess
    }
    let batch = directory.appendingPathComponent(UUID().uuidString)
    do {
      let file = try await copyPhoto(args.id, batch)
      let path = "app:/tmp/picked/\(batch.lastPathComponent)/\(file.lastPathComponent)"
      try context.registerPickedFiles(batch, paths: [(path, file.pathExtension)], for: call)
      return PhotoAsset(id: path, kind: .image, path: path)
    } catch {
      try? FileManager.default.removeItem(at: batch)
      throw named(error, for: call)
    }
  }
}

nonisolated private let noAccess = ModuleCallError.custom(
  code: "PermissionDenied", message: "The app cannot read the photo library.")
nonisolated private let noPhoto = ModuleCallError.custom(
  code: "NotFound", message: "The library has no such photo for this app.")

/// Gives a code to each PhotoKit error that an app can act on. Any other keeps the system's text.
nonisolated private func named(_ error: any Error, for call: CallContext) -> any Error {
  if Task.isCancelled { return ModuleCallError.cancelled(requestId: call.requestId) }
  switch error {
  case is CancellationError, PHPhotosError.userCancelled:
    return ModuleCallError.cancelled(requestId: call.requestId)
  case PHPhotosError.identifierNotFound, PHPhotosError.missingResource:
    return noPhoto
  case PHPhotosError.networkAccessRequired, PHPhotosError.networkError:
    return ModuleCallError.custom(
      code: "Unavailable", message: "The photo is in iCloud, and the network failed.")
  case PHPhotosError.accessRestricted, PHPhotosError.accessUserDenied:
    return noAccess
  default:
    return error
  }
}

/// A photo without a capture time matches neither bound, because a missing date compares as false.
nonisolated private func findPhotos(_ args: ExactPhotos_QueryLibraryArgs) async -> [LibraryPhoto] {
  func bound(_ comparison: String, _ milliseconds: Double?) -> NSPredicate? {
    milliseconds.map {
      NSPredicate(
        format: "creationDate \(comparison) %@", Date(timeIntervalSince1970: $0 / 1000) as NSDate)
    }
  }
  let options = PHFetchOptions()
  options.predicate = NSCompoundPredicate(
    andPredicateWithSubpredicates: [bound(">=", args.takenAfter), bound("<", args.takenBefore)]
      .compactMap { $0 })
  options.sortDescriptors = [NSSortDescriptor(key: "creationDate", ascending: false)]
  options.fetchLimit = Int(args.limit ?? 50)
  var photos: [LibraryPhoto] = []
  PHAsset.fetchAssets(with: .image, options: options).enumerateObjects { asset, _, _ in
    let taken = asset.creationDate.map { ($0.timeIntervalSince1970 * 1000).rounded(.down) }
    photos.append(LibraryPhoto(id: asset.localIdentifier, takenAt: taken))
  }
  return photos
}

/// Writes the photo as the library shows it, with the person's edits.
nonisolated private func copyPhoto(_ id: String, _ folder: URL) async throws -> URL {
  let found = PHAsset.fetchAssets(withLocalIdentifiers: [id], options: nil).firstObject
  guard let asset = found, asset.mediaType == .image else {
    throw noPhoto
  }
  let (data, type) = try await PhotoRequest().load(asset)
  guard !data.isEmpty else {
    throw ModuleCallError.custom(code: "Unsupported", message: "The file is empty.")
  }
  let kinds: [UTType] = [.jpeg, .png, .webP, .heic, .heif, .gif]
  guard let type = type.flatMap({ UTType($0) }), kinds.contains(type),
    let suffix = type.preferredFilenameExtension
  else {
    throw ModuleCallError.custom(
      code: "Unsupported", message: "The photo is not a JPEG, PNG, WebP, HEIC, HEIF or GIF file.")
  }
  guard data.count <= 50 * 1024 * 1024 else {
    throw ModuleCallError.custom(code: "TooLarge", message: "The photo is larger than 50 MiB.")
  }
  try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
  let file = folder.appendingPathComponent("photo.\(suffix)")
  try data.write(to: file)
  return file
}

/// One read of a photo's bytes, which can download them from iCloud. Cancelling the task settles it
/// at once, because PhotoKit need not answer a cancelled request.
private final class PhotoRequest: @unchecked Sendable {
  typealias Reply = CheckedContinuation<(Data, String?), any Error>
  private let lock = NSLock()
  private var reply: Reply?
  private var request: PHImageRequestID?
  private var cancelled = false

  func load(_ asset: PHAsset) async throws -> (Data, String?) {
    try await withTaskCancellationHandler {
      try await withCheckedThrowingContinuation { reply in
        lock.withLock { self.reply = reply }
        let options = PHImageRequestOptions()
        options.isNetworkAccessAllowed = true
        options.deliveryMode = .highQualityFormat
        let request = PHImageManager.default().requestImageDataAndOrientation(
          for: asset, options: options
        ) { [self] data, type, _, info in
          if let data { return settle(.success((data, type))) }
          if info?[PHImageCancelledKey] as? Bool == true {
            return settle(.failure(CancellationError()))
          }
          let error = info?[PHImageErrorKey] as? any Error
          settle(.failure(error ?? CocoaError(.fileReadUnknown)))
        }
        lock.withLock { self.request = request }
        if lock.withLock({ cancelled }) { cancel() }
      }
    } onCancel: {
      cancel()
    }
  }

  private func settle(_ result: Result<(Data, String?), any Error>) {
    let reply = lock.withLock {
      defer { self.reply = nil }
      return self.reply
    }
    reply?.resume(with: result)
  }

  private func cancel() {
    let request = lock.withLock {
      cancelled = true
      return self.request
    }
    if let request { PHImageManager.default().cancelImageRequest(request) }
    settle(.failure(CancellationError()))
  }
}
