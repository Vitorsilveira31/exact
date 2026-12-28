import CoreGraphics
import Foundation

/// A code in one picture, in the coordinates of the view.
struct Sighting {
  let format: BarcodeFormat
  let value: String
  let box: CGRect
  /// Counter-clockwise from the top left of the code. A mirrored picture shows them clockwise from
  /// the top right.
  let corners: [CGPoint]
}

/// Decides which codes are new in the picture.
struct Sightings {
  /// The camera misses a code in some frames, so a code is gone only after this many seconds.
  static let absence: TimeInterval = 1

  var formats: Set<BarcodeFormat> = []
  private var seen: [Code: TimeInterval] = [:]

  private struct Code: Hashable {
    let format: BarcodeFormat
    let value: String
  }

  init() {}

  /// Makes every code new again.
  mutating func forget() { seen = [:] }

  /// The wanted codes that were not in the picture before `now`.
  mutating func arrivals(_ codes: [Sighting], at now: TimeInterval) -> [DetectedBarcode] {
    seen = seen.filter { now - $0.value <= Self.absence }
    return codes.compactMap { code in
      let name = name(code)
      guard formats.contains(name.format), seen.updateValue(now, forKey: name) == nil else {
        return nil
      }
      return DetectedBarcode(
        rawValue: name.value, format: name.format,
        boundingBox: BarcodeBox(
          x: code.box.minX, y: code.box.minY, width: code.box.width, height: code.box.height),
        cornerPoints: clockwise(code.corners).map { BarcodePoint(x: $0.x, y: $0.y) })
    }
  }

  /// The corners as a person sees them, in the order of the web: clockwise from the top left of an
  /// upright code.
  private func clockwise(_ corners: [CGPoint]) -> [CGPoint] {
    guard corners.count == 4 else { return corners }
    // Twice the area, which is positive for a clockwise outline because y grows downwards.
    let area = zip(corners, corners.dropFirst() + corners.prefix(1)).reduce(0) {
      $0 + $1.0.x * $1.1.y - $1.1.x * $1.0.y
    }
    return area > 0
      ? corners.suffix(1) + corners.dropLast()
      : corners.prefix(1) + corners.dropFirst().reversed()
  }

  /// The camera reports UPC-A as EAN-13 with a leading zero.
  private func name(_ code: Sighting) -> Code {
    guard code.format == .ean13, code.value.hasPrefix("0"), formats.contains(.upcA) else {
      return Code(format: code.format, value: code.value)
    }
    return Code(format: .upcA, value: String(code.value.dropFirst()))
  }
}
