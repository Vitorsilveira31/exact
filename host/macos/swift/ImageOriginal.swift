import Foundation
import ImageIO

struct MacImageOriginal {
  private var readFile: (() -> Data?)?

  /// Keeps which file `name` was, and not its bytes, which a thumbnail does not need.
  mutating func keep(_ files: ExactAppFiles, _ name: String, _ file: AppImageFile?) {
    readFile = {
      guard let file,
        let (bytes, now) = try? files.imageBytes(name, limit: ImagePixels.encodedLimit),
        let now, file.same(now)
      else { return nil }
      return bytes
    }
  }

  func read(_ name: String) -> Data? {
    if let readFile { return readFile() }
    var data: Data?
    _ = try? imageDataURL(name, limit: ImagePixels.encodedLimit) { data = $0 }
    return data
  }
}

extension SceneImageView: ExactImageSource {}
