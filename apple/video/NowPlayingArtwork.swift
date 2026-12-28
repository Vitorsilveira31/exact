import ImageIO
import MediaPlayer

/// Loads the picture that the system's controls show for a player.
@MainActor final class NowPlayingArtwork {
  private var address = ""
  private var picture: MPMediaItemArtwork?
  private var loading: Task<Void, Never>?

  /// The picture of this address, or nil until `loaded` runs.
  func at(
    _ next: String, retry: Bool = false, loaded: @escaping @MainActor () -> Void
  ) -> MPMediaItemArtwork? {
    if next.utf8.elementsEqual(address.utf8) {
      guard retry, picture == nil, loading == nil else { return picture }
    }
    loading?.cancel()
    (address, picture, loading) = (next, nil, nil)
    guard !next.isEmpty else { return nil }
    loading = Task { [weak self] in
      let picture = await Self.load(next)
      guard !Task.isCancelled, let self else { return }
      self.loading = nil
      guard let picture else { return }
      self.picture = picture
      loaded()
    }
    return nil
  }

  /// Decodes off the main thread, and no more pixels than the Lock Screen needs.
  @concurrent nonisolated private static func load(_ address: String) async -> MPMediaItemArtwork? {
    let source: CGImageSource?
    if let url = URL(string: address), ["https", "http"].contains(url.scheme?.lowercased()) {
      guard let data = try? await fetch(url) else { return nil }
      source = CGImageSourceCreateWithData(data as CFData, nil)
    } else {
      guard let file = file(address) else { return nil }
      source = CGImageSourceCreateWithURL(file as CFURL, nil)
    }
    let options: [CFString: Any] = [
      kCGImageSourceCreateThumbnailFromImageAlways: true,
      kCGImageSourceCreateThumbnailWithTransform: true,
      kCGImageSourceThumbnailMaxPixelSize: 1024,
    ]
    guard let source,
      let image = CGImageSourceCreateThumbnailAtIndex(source, 0, options as CFDictionary)
    else { return nil }
    let picture = UIImage(cgImage: image)
    // The system asks for it on a queue of its own.
    return MPMediaItemArtwork(boundsSize: picture.size) { @Sendable _ in picture }
  }

  @concurrent nonisolated private static func fetch(_ url: URL) async throws -> Data? {
    let (bytes, response) = try await URLSession.shared.bytes(from: url)
    guard let http = response as? HTTPURLResponse, (200..<300).contains(http.statusCode) else {
      bytes.task.cancel()
      return nil
    }
    var data = Data()
    for try await byte in bytes {
      data.append(byte)
      if data.count > 16 * 1024 * 1024 {
        bytes.task.cancel()
        return nil
      }
    }
    return data
  }

  nonisolated private static func file(_ address: String) -> URL? {
    if address.hasPrefix("app:/") {
      return ExactAppFiles(home: NSHomeDirectory(), mac: nil).url(address)
    }
    var path = address
    while path.hasPrefix("./") { path.removeFirst(2) }
    return ExactAppFiles.bundledMedia(path, in: Bundle.main.bundleURL)
  }

  deinit { loading?.cancel() }
}
