import Foundation
import ImageIO

/// A decoded cache entry needs the source name only in apps with picture sources.
struct PictureSource {
  let name: String
}

/// URLSession validates one pixel off the UI thread. The loader decodes the displayed size.
final class SourcePictures {
  private let lock = NSLock()
  private struct Stored {
    let bytes: Data
    var evictions: [AnyHashable: () -> Void] = [:]
  }
  private var stored: [String: Stored] = [:]

  private final class Entry {
    weak var store: SourcePictures?
    let key = "picture:" + UUID().uuidString

    init(_ store: SourcePictures, _ data: Data) {
      self.store = store
      store.lock.withLock { store.stored[key] = Stored(bytes: data) }
    }

    deinit {
      guard let store else { return }
      let evictions = store.lock.withLock { store.stored.removeValue(forKey: key)?.evictions }
      guard let evictions, !evictions.isEmpty else { return }
      DispatchQueue.main.async { for evict in evictions.values { evict() } }
    }
  }

  func receive(_ request: UnsafeMutableRawPointer) -> ((Data) -> Data?)? {
    guard exact_request_picture(request, nil, { _ in }) else { return nil }
    return { [self] data in
      guard let source = ImagePixels.source(data),
        CGImageSourceGetStatus(source) == .statusComplete,
        CGImageSourceGetType(source) as String? != "public.svg-image",
        let (_, size) = try? ImagePixels.decode(source, limit: { _ in 1 })
      else { return nil }
      let entry = Entry(self, data)
      exact_request_picture(request, Unmanaged.passRetained(entry).toOpaque()) {
        Unmanaged<Entry>.fromOpaque($0!).release()
      }
      return Data(
        #"{"src":"\#(entry.key)","width":\#(Int(size.width)),"height":\#(Int(size.height))}"#.utf8)
    }
  }

  func read(_ key: String) -> Data? {
    key.hasPrefix("picture:") ? lock.withLock { stored[key]?.bytes } : nil
  }

  /// The engine can release a picture on another thread while the loader caches a size.
  func onRelease<Key: Hashable>(_ name: String, _ key: Key, _ evict: (() -> Void)?) {
    guard name.hasPrefix("picture:") else { return }
    let live = lock.withLock {
      guard stored[name] != nil else { return false }
      stored[name]?.evictions[key] = evict
      return true
    }
    if !live { evict?() }
  }

  func expired(_ key: String) -> Bool { key.hasPrefix("picture:") && read(key) == nil }
}
