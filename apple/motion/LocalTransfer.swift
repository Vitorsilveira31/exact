@MainActor
protocol LocalPreview: AnyObject {
  func finish()
}

final class LocalLinkTransfer {
  let type: String
  let data: String
  let confined: Bool
  let moves: Bool
  weak var owner: AnyObject?
  @MainActor var ticket: UInt64 = 0
  @MainActor var reports = false
  @MainActor var proposed: (node: UInt32, generation: UInt32)?
  @MainActor var preview: LocalPreview?
  @MainActor private(set) var ended = false

  let origin: (UInt64, UInt32)?

  init(
    type: String, data: String, origin: (UInt64, UInt32)? = nil, confined: Bool = false,
    moves: Bool = false
  ) {
    self.origin = origin
    self.confined = confined
    self.moves = moves
    self.type = type
    self.data = data
  }

  func belongs(to host: AnyObject, _ scene: Snapshot) -> Bool {
    !confined || originated(in: host, scene)
  }

  func originated(in host: AnyObject, _ scene: Snapshot) -> Bool {
    guard let origin else { return false }
    return owner === host && origin == (scene.header.session, scene.header.generation)
  }

  // Release and cancellation are terminal. Detach before a leave can
  // synchronously propose a new path on the same transfer.
  @MainActor func end() -> LocalPreview? {
    ended = true
    defer { preview = nil }
    return preview
  }
}
