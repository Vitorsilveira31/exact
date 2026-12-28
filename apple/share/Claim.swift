import Foundation

@MainActor private final class ShareClaim {
  let file: URL
  let id: String
  var removing = false

  init?(_ file: URL) {
    // The sequence can restart when the inbox empties. The UUID belongs to the save.
    let name = file.deletingPathExtension().lastPathComponent
    guard let uuid = UUID(uuidString: String(name.suffix(36))) else { return nil }
    self.file = file
    id = uuid.uuidString
  }
}

extension SessionView: ExactShareReceiver {
  fileprivate var shareClaim: ShareClaim? {
    get { objc_getAssociatedObject(self, shareKey) as? ShareClaim }
    set { objc_setAssociatedObject(self, shareKey, newValue, .OBJC_ASSOCIATION_RETAIN_NONATOMIC) }
  }

  func acknowledgeShare(_ id: String) async throws -> Bool {
    guard let claim = shareClaim, !claim.removing, id == claim.id else { return false }
    claim.removing = true
    defer { claim.removing = false }
    let file = claim.file
    try await Task.detached { try FileManager.default.removeItem(at: file) }.value
    shareClaim = nil
    return true
  }

  func openNextShare(while live: @escaping @MainActor () -> Bool) async throws -> Bool? {
    guard shareClaim == nil else { return nil }
    return try await openOldestShare(while: live)
  }

  // Not detached, so that `live` sees the cancellation of the caller's task.
  private nonisolated func openOldestShare(
    while live: @escaping @MainActor () -> Bool
  ) async throws -> Bool? {
    let inbox = try ShareInbox.shared(shareGroup)
    var delivery: ShareDelivery?
    try await inbox.deliver { text, file in
      guard let value = shareValue(text) else { return false }
      delivery = await MainActor.run { live() ? self.presentShare(value, file) : .retry }
      return false
    }
    if let delivery { return delivery == .claimed ? true : nil }
    // Another delivery can hold the oldest file's lock.
    return try inbox.pending().isEmpty ? false : nil
  }
}

@MainActor func awaitingShareAcknowledgement(_ view: SessionView) -> Bool {
  view.shareClaim != nil
}

@MainActor func openShare(_ view: SessionView, _ location: String, _ file: URL) -> ShareDelivery {
  guard let claim = ShareClaim(file) else { return .retry }
  let separator = location.contains("?") ? "&" : "?"
  view.open(location + separator + "shareId=" + claim.id)
  if view.failure == nil { view.shareClaim = claim }
  return .claimed
}
