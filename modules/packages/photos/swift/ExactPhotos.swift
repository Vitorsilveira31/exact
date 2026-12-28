// ExactPhotos: Apple Swift 6 PHPickerViewController adapter for `@exact/photos`
// (`picker` Beta slice, LLP 1209.003 D1, LLP 1172.008.000 §3.5).
// Permissionless system photo/video picker with MIME/UTType + byte-size validation,
// session-scoped temp-file handoff, and deterministic `destroy()` cleanup (P12).

import ExactModules
import Foundation
import PhotosUI
import UniformTypeIdentifiers

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

public struct ExactPhotoPickPolicy: Sendable, Equatable {
  public let maxCount: Int
  public let maxBytesPerItem: Int64
  public let allowImages: Bool
  public let allowVideos: Bool

  public init(
    maxCount: Int = 16,
    maxBytesPerItem: Int64 = 50 * 1024 * 1024,
    allowImages: Bool = true,
    allowVideos: Bool = true
  ) {
    self.maxCount = min(max(maxCount, 1), 64)
    self.maxBytesPerItem = max(maxBytesPerItem, 1)
    self.allowImages = allowImages
    self.allowVideos = allowVideos
  }
}

public struct ExactPickedPhoto: Sendable, Equatable {
  public let id: String
  public let kind: String
  public let mimeType: String
  public let byteLength: Int64
  public let stagedFileUrl: URL

  public init(id: String, kind: String, mimeType: String, byteLength: Int64, stagedFileUrl: URL) {
    self.id = id
    self.kind = kind
    self.mimeType = mimeType
    self.byteLength = byteLength
    self.stagedFileUrl = stagedFileUrl
  }
}

public func exactAllowedPhotoMime(_ mime: String, policy: ExactPhotoPickPolicy) -> String? {
  let norm = mime.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
  let imageMimes: Set<String> = [
    "image/jpeg", "image/png", "image/webp", "image/heic", "image/heif", "image/gif",
  ]
  let videoMimes: Set<String> = ["video/mp4", "video/quicktime", "video/webm"]
  if policy.allowImages, imageMimes.contains(norm) {
    return "image"
  }
  if policy.allowVideos, videoMimes.contains(norm) {
    return "video"
  }
  return nil
}

/// One pick, bound to its request ID and its own controller, from presentation until exactly
/// one of completion, cancellation or `destroy()` claims it. Fields are guarded by the session lock.
private final class PendingPick: @unchecked Sendable {
  let requestId: UInt64
  var completion: (@Sendable (Result<[ExactPickedPhoto], Error>) -> Void)?
  var progress: [Progress] = []
  var delegate: ExactPhotosPickerDelegate?
  weak var controller: PHPickerViewController?

  init(
    requestId: UInt64,
    completion: @escaping @Sendable (Result<[ExactPickedPhoto], Error>) -> Void
  ) {
    self.requestId = requestId
    self.completion = completion
  }
}

/// What the winner of a pick's claim settles: its completion, loads and controller.
private struct ClaimedPick {
  let requestId: UInt64
  let completion: (@Sendable (Result<[ExactPickedPhoto], Error>) -> Void)?
  let progress: [Progress]
  let controller: PHPickerViewController?
}

private final class PhotosSessionState: @unchecked Sendable {
  let lock = NSLock()
  var active: PendingPick?
  var stagedFiles: [URL] = []
  var destroyed = false
  var nextPickNumber: UInt64 = 0

  func allocatePickName() -> String {
    lock.withLock {
      nextPickNumber += 1
      return "picked-\(nextPickNumber)"
    }
  }

  /// Retires `pick` if it is still the active pick. Hold `lock`; a retired pick claims nothing.
  func claimLocked(_ pick: PendingPick) -> ClaimedPick? {
    guard active === pick else { return nil }
    active = nil
    let claimed = ClaimedPick(
      requestId: pick.requestId,
      completion: pick.completion,
      progress: pick.progress,
      controller: pick.controller
    )
    pick.completion = nil
    pick.progress.removeAll()
    pick.delegate = nil
    return claimed
  }
}

/// Only the system can create a `PHPickerResult`. The adapter needs just these two fields.
struct ExactPhotosSelection {
  let provider: NSItemProvider
  let assetIdentifier: String?
}

/// Routes one controller's callbacks to the pick it was presented for, so a controller whose
/// pick was retired can never settle a later pick.
@MainActor
final class ExactPhotosPickerDelegate: NSObject, PHPickerViewControllerDelegate {
  private weak var pick: PendingPick?
  private weak var session: ExactPhotosSession?

  fileprivate init(pick: PendingPick, session: ExactPhotosSession) {
    self.pick = pick
    self.session = session
  }

  func picker(_ picker: PHPickerViewController, didFinishPicking results: [PHPickerResult]) {
    finish(
      results.map {
        ExactPhotosSelection(provider: $0.itemProvider, assetIdentifier: $0.assetIdentifier)
      })
  }

  func finish(_ selection: [ExactPhotosSelection]) {
    guard let pick, let session else { return }
    if let controller = pick.controller { dismissPicker(controller) }
    session.finishPicking(pick, selection: selection)
  }
}

#if os(macOS)
  @MainActor private func dismissPicker(_ picker: PHPickerViewController) {
    if let sheet = picker.viewIfLoaded?.window { sheet.sheetParent?.endSheet(sheet) }
  }
#else
  extension ExactPhotosPickerDelegate: UIAdaptivePresentationControllerDelegate {
    func presentationControllerDidDismiss(_ controller: UIPresentationController) {
      finish([])
    }
  }
  @MainActor private func dismissPicker(_ picker: PHPickerViewController) {
    picker.dismiss(animated: true)
  }
#endif

/// Session-scoped Apple PHPicker adapter (`@exact/photos`, `picker` slice)
/// conforming directly to the schema-generated `ExactPhotosPickerSlice` protocol.
/// Holds zero process-wide mutable state (P12).
public final class ExactPhotosSession: NSObject, ExactPhotosPickerSlice, @unchecked Sendable {
  nonisolated public let packageId = "@exact/photos"
  nonisolated public let sliceName = "picker"

  nonisolated private let sessionId: UInt64
  nonisolated private let generation: UInt64
  nonisolated private let policy: ExactPhotoPickPolicy
  nonisolated private let stagingDir: URL
  nonisolated private let state = PhotosSessionState()
  @MainActor private let presentPicker: (@MainActor (PHPickerViewController) -> Void)?

  public init(
    sessionId: UInt64,
    generation: UInt64,
    policy: ExactPhotoPickPolicy = ExactPhotoPickPolicy(),
    tempBaseDir: URL = FileManager.default.temporaryDirectory,
    presentPicker: (@MainActor (PHPickerViewController) -> Void)? = nil
  ) {
    self.sessionId = sessionId
    self.generation = generation
    self.policy = policy
    self.stagingDir = tempBaseDir.appendingPathComponent(
      "exact-photos-\(sessionId)-\(generation)",
      isDirectory: true
    )
    self.presentPicker = presentPicker
    super.init()
  }

  @MainActor
  public func pickMedia(
    context: CallContext,
    args: ExactPhotos_PickMediaArgs
  ) async throws -> [PhotoAsset] {
    try args.validate()
    guard let presentPicker else {
      throw ModuleCallError.custom(
        code: "NoPresenter",
        message: "configure presentPicker on ExactPhotosSession to present PHPickerViewController"
      )
    }
    try Task.checkCancellation()
    let requestId = context.requestId
    let picked: [ExactPickedPhoto] = try await withTaskCancellationHandler {
      try await withCheckedThrowingContinuation { continuation in
        do {
          let picker = try makePickerViewController(context: context) { result in
            continuation.resume(with: result)
          }
          presentPicker(picker)
          if Task.isCancelled {
            cancelPendingPick(requestId: requestId)
          }
        } catch {
          continuation.resume(throwing: error)
        }
      }
    } onCancel: {
      cancelPendingPick(requestId: requestId)
    }
    return picked.map { item in
      PhotoAsset(id: item.id, kind: item.kind == "video" ? .video : .image)
    }
  }

  /// Settles the pick bound to `requestId` as cancelled, stops its loads and dismisses its
  /// controller. A request that is no longer active is left alone.
  nonisolated func cancelPendingPick(requestId: UInt64) {
    let claimed = state.lock.withLock { () -> ClaimedPick? in
      guard let pick = state.active, pick.requestId == requestId else { return nil }
      return state.claimLocked(pick)
    }
    if let claimed {
      retire(claimed)
    }
  }

  nonisolated private func retire(_ claimed: ClaimedPick) {
    for progress in claimed.progress {
      progress.cancel()
    }
    if let controller = claimed.controller {
      Task { @MainActor in dismissPicker(controller) }
    }
    claimed.completion?(.failure(ModuleCallError.cancelled(requestId: claimed.requestId)))
  }

  /// Settles `pick` with `result` if this call wins its claim, and reports whether it won.
  nonisolated private func settle(
    _ pick: PendingPick,
    _ result: Result<[ExactPickedPhoto], Error>
  ) -> Bool {
    guard let claimed = state.lock.withLock({ state.claimLocked(pick) }) else { return false }
    claimed.completion?(result)
    return true
  }

  nonisolated public func destroy(sessionId: UInt64) async {
    guard sessionId == self.sessionId else { return }
    destroy()
  }

  /// Builds a permissionless `PHPickerConfiguration` matching this session's policy.
  @MainActor
  public func makeConfiguration() -> PHPickerConfiguration {
    var config = PHPickerConfiguration()
    config.selectionLimit = policy.maxCount
    if policy.maxCount > 1 {
      config.selection = .ordered
    }
    if policy.allowImages && policy.allowVideos {
      config.filter = .any(of: [.images, .videos])
    } else if policy.allowVideos {
      config.filter = .videos
    } else {
      config.filter = .images
    }
    config.preferredAssetRepresentationMode = .compatible
    return config
  }

  /// Creates a configured `PHPickerViewController` bound to this session.
  @MainActor
  public func makePickerViewController(
    context: CallContext,
    completion: @escaping @Sendable (Result<[ExactPickedPhoto], Error>) -> Void
  ) throws -> PHPickerViewController {
    guard context.sessionId == sessionId, context.generation == generation else {
      throw ModuleCallError.staleLease(leaseId: context.requestId)
    }
    guard context.userActivation, context.foreground else {
      throw ModuleCallError.custom(
        code: "UserActivationRequired",
        message: "pickMedia requires foreground user activation"
      )
    }
    let pick = PendingPick(requestId: context.requestId, completion: completion)
    let picker = PHPickerViewController(configuration: makeConfiguration())
    let delegate = ExactPhotosPickerDelegate(pick: pick, session: self)
    picker.delegate = delegate
    #if os(iOS)
      picker.presentationController?.delegate = delegate
    #endif
    try state.lock.withLock {
      if state.destroyed {
        throw ModuleCallError.cancelled(requestId: context.requestId)
      }
      if state.active != nil {
        throw ModuleCallError.busy(resource: "picker-sheet")
      }
      pick.delegate = delegate
      pick.controller = picker
      state.active = pick
    }
    return picker
  }

  /// Each load fills its slot in picker order. Cancellation and `destroy()` can still claim
  /// the pick while files load. A failed batch or a lost claim removes every staged file.
  @MainActor
  fileprivate func finishPicking(_ pick: PendingPick, selection: [ExactPhotosSelection]) {
    guard state.lock.withLock({ state.active === pick }) else { return }
    if selection.isEmpty {
      _ = settle(pick, .failure(ModuleCallError.cancelled(requestId: pick.requestId)))
      return
    }
    guard selection.count <= policy.maxCount else {
      let error = ModuleCallError.invalidArgument(
        field: "results",
        detail: "selection exceeds limit \(policy.maxCount)"
      )
      _ = settle(pick, .failure(error))
      return
    }

    let group = DispatchGroup()
    let resultsLock = NSLock()
    final class CollectBox: @unchecked Sendable {
      var picked: [ExactPickedPhoto?]
      var firstError: Error?

      init(count: Int) {
        picked = Array(repeating: nil, count: count)
      }
    }
    let collected = CollectBox(count: selection.count)

    for (index, item) in selection.enumerated() {
      let provider = item.provider
      let typeId: String
      if policy.allowImages && provider.hasItemConformingToTypeIdentifier(UTType.image.identifier) {
        typeId = UTType.image.identifier
      } else if policy.allowVideos
        && provider.hasItemConformingToTypeIdentifier(UTType.movie.identifier)
      {
        typeId = UTType.movie.identifier
      } else {
        resultsLock.withLock {
          collected.firstError =
            collected.firstError
            ?? ModuleCallError.invalidArgument(
              field: "mimeType",
              detail: "selected attachment is not an allowed image or video type"
            )
        }
        continue
      }

      group.enter()
      let fileName = state.allocatePickName()
      let assetId = item.assetIdentifier ?? fileName
      let progress = provider.loadFileRepresentation(forTypeIdentifier: typeId) {
        [weak self] url, error in
        defer { group.leave() }
        guard let self else { return }
        do {
          if let error { throw error }
          guard let sourceUrl = url else {
            throw ModuleCallError.custom(
              code: "MissingFile",
              message: "The picker returned no file for item \(index + 1). Select it again."
            )
          }
          let staged = try self.stageFile(
            for: pick,
            sourceUrl: sourceUrl,
            assetId: assetId,
            fileName: fileName,
            typeId: typeId
          )
          resultsLock.withLock { collected.picked[index] = staged }
        } catch {
          resultsLock.withLock { collected.firstError = collected.firstError ?? error }
        }
      }
      state.lock.withLock {
        if state.active === pick {
          pick.progress.append(progress)
        } else {
          progress.cancel()
        }
      }
    }

    // Without `@Sendable` this closure inherits the main actor and traps on the global queue.
    group.notify(queue: .global(qos: .userInitiated)) { @Sendable in
      let (picked, err) = resultsLock.withLock { (collected.picked, collected.firstError) }
      let items = picked.compactMap { $0 }
      if let err {
        self.unstage(items.map(\.stagedFileUrl))
        _ = self.settle(pick, .failure(err))
      } else if !self.settle(pick, .success(items)) {
        self.unstage(items.map(\.stagedFileUrl))
      }
    }
  }

  /// Deletes the files of a failed batch so no partial selection stays staged (P13).
  nonisolated private func unstage(_ files: [URL]) {
    state.lock.withLock {
      state.stagedFiles.removeAll { files.contains($0) }
    }
    for file in files {
      try? FileManager.default.removeItem(at: file)
    }
  }

  nonisolated private func stageFile(
    for pick: PendingPick,
    sourceUrl: URL,
    assetId: String,
    fileName: String,
    typeId: String
  ) throws -> ExactPickedPhoto {
    let utType = UTType(filenameExtension: sourceUrl.pathExtension) ?? UTType(typeId)
    let mime = utType?.preferredMIMEType ?? "application/octet-stream"
    guard let kind = exactAllowedPhotoMime(mime, policy: policy) else {
      throw ModuleCallError.invalidArgument(
        field: "mimeType",
        detail: "unsupported attachment MIME \(mime)"
      )
    }
    let values = try sourceUrl.resourceValues(forKeys: [.fileSizeKey])
    let size = Int64(values.fileSize ?? 0)
    guard size > 0, size <= policy.maxBytesPerItem else {
      throw ModuleCallError.invalidArgument(
        field: "fileSize",
        detail: "file size \(size) outside 1..=\(policy.maxBytesPerItem)"
      )
    }
    let ext = sourceUrl.pathExtension.isEmpty ? "bin" : sourceUrl.pathExtension
    let destUrl = stagingDir.appendingPathComponent("\(fileName).\(ext)")
    let cancelled = ModuleCallError.cancelled(requestId: pick.requestId)
    if state.lock.withLock({ state.destroyed || state.active !== pick }) {
      throw cancelled
    }
    try FileManager.default.createDirectory(at: stagingDir, withIntermediateDirectories: true)
    try FileManager.default.copyItem(at: sourceUrl, to: destUrl)
    let kept = state.lock.withLock {
      if state.destroyed || state.active !== pick {
        return false
      }
      state.stagedFiles.append(destUrl)
      return true
    }
    if !kept {
      try? FileManager.default.removeItem(at: destUrl)
      if state.lock.withLock({ state.destroyed }) {
        try? FileManager.default.removeItem(atPath: stagingDir.path)
      }
      throw cancelled
    }
    return ExactPickedPhoto(
      id: assetId,
      kind: kind,
      mimeType: mime,
      byteLength: size,
      stagedFileUrl: destUrl
    )
  }

  /// Cancels in-flight file loads and deletes all staged temp files owned by this session.
  nonisolated public func destroy() {
    let (claimed, files) = state.lock.withLock { () -> (ClaimedPick?, [URL]) in
      state.destroyed = true
      let claimed = state.active.flatMap { state.claimLocked($0) }
      let f = state.stagedFiles
      state.stagedFiles.removeAll()
      return (claimed, f)
    }
    if let claimed {
      retire(claimed)
    }
    for file in files {
      try? FileManager.default.removeItem(at: file)
    }
    try? FileManager.default.removeItem(at: stagingDir)
  }
}
