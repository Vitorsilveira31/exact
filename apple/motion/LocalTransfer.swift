@MainActor
protocol LocalPreview: AnyObject {
  func finish()
}

final class LocalLinkTransfer {
  let type: String
  let data: String
  @MainActor var preview: LocalPreview?
  @MainActor private(set) var ended = false

  init(type: String, data: String) {
    self.type = type
    self.data = data
  }

  // Release and cancellation are terminal. Detach before a leave can
  // synchronously propose a new path on the same transfer.
  @MainActor func end() -> LocalPreview? {
    ended = true
    defer { preview = nil }
    return preview
  }
}
