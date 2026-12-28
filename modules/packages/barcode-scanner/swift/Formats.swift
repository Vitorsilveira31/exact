import AVFoundation

/// The kinds of code that AVFoundation decodes.
enum ScannerFormats {
  static let names: [AVMetadataObject.ObjectType: BarcodeFormat] = [
    .aztec: .aztec, .codabar: .codabar, .code39: .code39, .code93: .code93, .code128: .code128,
    .dataMatrix: .dataMatrix, .ean8: .ean8, .ean13: .ean13, .interleaved2of5: .itf, .itf14: .itf,
    .pdf417: .pdf417, .qr: .qrCode, .upce: .upcE,
  ]

  /// What a camera with the `available` kinds has to look for.
  static func types(
    of formats: Set<BarcodeFormat>, among available: [AVMetadataObject.ObjectType]
  ) -> [AVMetadataObject.ObjectType] {
    available.filter { type in
      guard let name = names[type] else { return false }
      // UPC-A arrives as EAN-13.
      return formats.contains(name) || name == .ean13 && formats.contains(.upcA)
    }
  }
}
