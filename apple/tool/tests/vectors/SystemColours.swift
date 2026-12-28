import UIKit

@main struct SystemColours {
  static func accepts(_ bytes: [UInt8]) -> Bool {
    guard let (_, end) = try? VectorRecord.decode(Data(bytes)) else { return false }
    return end == bytes.count
  }

  @MainActor static func fills(_ view: VectorView) -> [CGColor?] {
    func shapes(_ layer: CALayer) -> [CAShapeLayer] {
      ((layer as? CAShapeLayer).map { [$0] } ?? []) + (layer.sublayers ?? []).flatMap(shapes)
    }
    return shapes(view.layer).flatMap { [$0.fillColor, $0.strokeColor] }
  }

  /// The start of the gradient's bitmap.
  @MainActor static func gradient(_ view: VectorView) -> [CGFloat] {
    func images(_ layer: CALayer) -> [CGImage] {
      let own = layer.contents.map { [$0 as! CGImage] } ?? []
      return own + (layer.sublayers ?? []).flatMap(images)
    }
    let images = images(view.layer)
    precondition(images.count == 1)
    var pixel = [UInt8](repeating: 0, count: 4)
    let context = CGContext(
      data: &pixel, width: 1, height: 1, bitsPerComponent: 8, bytesPerRow: 4,
      space: CGColorSpace(name: CGColorSpace.sRGB)!,
      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    context.interpolationQuality = .none
    let (width, height) = (CGFloat(images[0].width), CGFloat(images[0].height))
    context.draw(images[0], in: CGRect(x: 0, y: 0, width: width, height: height))
    return pixel.map { CGFloat($0) / 255 }
  }

  @MainActor static func main() throws {
    let bytes = [UInt8](try Data(contentsOf: URL(fileURLWithPath: "drawing")))
    precondition(bytes[0] & 48 == 48)
    precondition((try? VectorRecord.decodeRuntime(Data(bytes))) == nil)
    #if !VECTOR_SYSTEM_COLOURS
      precondition(!accepts(bytes))
    #else
      precondition(accepts(bytes))
      for length in 0..<bytes.count { precondition(!accepts(Array(bytes[..<length]))) }
      precondition(!accepts([bytes[0] ^ 32] + bytes[1...]))
      // Paint tag 5 comes before each of these roles.
      let canvas = bytes.indices.dropLast().first {
        bytes[$0] == 5 && systemColour(UInt32(bytes[$0 + 1])) == .systemBackground
      }!
      for role in [0, 3, 255] as [UInt8] {
        var unknown = bytes
        unknown[canvas + 1] = role
        precondition(!accepts(unknown), "role \(role)")
      }

      let (record, _) = try VectorRecord.decode(Data(bytes))
      let view = VectorView(record: record)
      view.frame = CGRect(x: 0, y: 0, width: 60, height: 20)
      let secondary = (1...255).first { systemColour(UInt32($0)) == .secondaryLabel }!
      let system = VectorView.paintColour(2, UInt32(secondary), UInt32(secondary))
      let literal = VectorView.paintColour(1, 0x3c3c_4399, 0xebeb_f599)
      var seen = Set<[CGFloat]>()
      for style in [UIUserInterfaceStyle.light, .dark, .light] {
        for contrast in [UIAccessibilityContrast.normal, .high] {
          view.traitOverrides.userInterfaceStyle = style
          view.traitOverrides.accessibilityContrast = contrast
          view.traitOverrides.userInterfaceLevel = .elevated
          view.updateTraitsIfNeeded()
          view.layoutIfNeeded()
          let traits = UITraitCollection {
            $0.userInterfaceStyle = style
            $0.accessibilityContrast = contrast
            $0.userInterfaceLevel = .base
          }
          for colour in [system, literal, system] {
            view.setRow(0, color: colour)
            let paints = fills(view)
            let expected =
              colour === system ? paints[1] : literal.resolvedColor(with: traits).cgColor
            precondition(paints[paints.count - 2] == expected)
          }
          let fills = fills(view)
          for colour in [
            UIColor.secondarySystemGroupedBackground, .secondaryLabel, .systemBackground,
          ] {
            let expected = colour.resolvedColor(with: traits).cgColor
            precondition(fills.contains(expected), "\(colour) in \(traits)")
          }
          let red = UIColor.systemRed.resolvedColor(with: traits).cgColor.components!
          precondition(zip(gradient(view), red).allSatisfy { abs($0 - $1) < 0.02 })
          seen.insert(fills.compactMap { $0?.components }.flatMap { $0 })
        }
      }
      precondition(seen.count == 4, "each appearance has colours of its own")
    #endif
  }
}
