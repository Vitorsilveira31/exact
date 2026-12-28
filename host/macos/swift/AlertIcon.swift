import AppKit

/// An alert's own `image`, which AppKit shows in place of the app's icon (LLP 1258.001).
struct MacAlertIcon {
  private struct Picture: Equatable {
    var bitmap: CGImage?
    var symbol = ""
    /// The bytes of its colors, because a color for light and dark mode equals no other.
    var style: [UInt8]?
    var weight = NSFont.Weight.regular
    var name = ""
  }
  private var shown = Picture()

  mutating func sync(_ alert: NSAlert?, _ dialog: UInt32, _ scene: Snapshot, _ host: SessionView?) {
    guard let alert, let host else { return }
    let (next, style) = Self.picture(dialog, scene, host)
    guard next != shown else { return }
    shown = next
    // Without an icon of its own an alert shows the app's.
    alert.icon = Self.image(next, style)
  }

  private static func picture(
    _ dialog: UInt32, _ scene: Snapshot, _ host: SessionView
  ) -> (Picture, ExactSceneImageStyle?) {
    var next = Picture()
    guard
      let id = scene.children(dialog).first(where: {
        scene.node($0)?.kind == SceneKind.image.rawValue
      })
    else { return (next, nil) }
    next.name = scene.name(id)
    let source: ExactSceneImageSource? = scene.row(id, .imagesource)
    guard source?.kind == 2 else {
      next.bitmap = (host.views[id] as? SceneImageView)?.currentImage
      return (next, nil)
    }
    let style: ExactSceneImageStyle? = scene.row(id, .imagestyle)
    next.symbol = scene.sideText(id, .imagesource)
    next.style = style.map { row in withUnsafeBytes(of: row) { [UInt8]($0) } }
    next.weight = macSymbolWeight(scene, id)
    return (next, style)
  }

  private static func image(_ picture: Picture, _ style: ExactSceneImageStyle?) -> NSImage? {
    let side: CGFloat = 64
    let image: NSImage?
    if let bitmap = picture.bitmap {
      let scale = side / CGFloat(max(bitmap.width, bitmap.height))
      image = NSImage(
        cgImage: bitmap,
        size: NSSize(width: CGFloat(bitmap.width) * scale, height: CGFloat(bitmap.height) * scale))
    } else if !picture.symbol.isEmpty {
      var config = NSImage.SymbolConfiguration(pointSize: side * 0.75, weight: picture.weight)
      let tint = style.flatMap { $0.tint == 1 ? macCaptionColor($0.light, $0.dark) : nil }
      if let paint = symbolPaint(style, tint) ?? tint.map({ .init(paletteColors: [$0]) }) {
        config = config.applying(paint)
      }
      image =
        macTemplateIcon(picture.symbol, side, tint: tint)
        ?? symbolNamed(
          picture.symbol, { NSImage(systemSymbolName: $0, accessibilityDescription: nil) })?
        .withSymbolConfiguration(config)
    } else {
      image = nil
    }
    image?.accessibilityDescription = picture.name.isEmpty ? nil : picture.name
    return image
  }
}

/// A picture can finish loading after its alert opened.
@MainActor func refreshMacAlertIcon(_ host: SessionView, _ image: UInt32) {
  guard let scene = host.snapshot, let dialog = UInt32(exactly: scene.parent(image)),
    let presentation = (host.dialogHostStorage as? MacDialogHost)?.openAlerts[dialog]
  else { return }
  presentation.icon.sync(presentation.alert, dialog, scene, host)
}
