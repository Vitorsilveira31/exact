import AppKit

/// The cell or image box still measures the glyph. This view draws it, except in a pressed or
/// disabled button, where the cell draws it with the ink of that state.
private final class ReplacingSymbol: NSImageView {
  private var name = ""
  private var value: UInt32 = 0
  private var owner: (UInt32, UInt32)?
  weak var cellOwner: NSButtonCell?

  override func hitTest(_ point: NSPoint) -> NSView? { nil }
  override func isAccessibilityElement() -> Bool { false }

  func place() {
    guard let parent = superview else { return }
    let room: CGRect
    if let box = parent as? SceneImageView, let image {
      room = box.symbolRect(image.size, in: box.bounds)
    } else {
      // A bezel color puts the cell into another button, whose bounds it would answer for.
      cellOwner?.controlView = parent
      room = cellOwner?.imageRect(forBounds: parent.bounds) ?? parent.bounds
    }
    if frame != room { frame = room }
  }

  override func resize(withOldSuperviewSize oldSize: NSSize) { place() }

  func show(_ glyph: NSImage, _ next: String, _ identity: (UInt32, UInt32), _ level: UInt32) {
    let same = owner.map { $0 == identity } ?? false
    if #available(macOS 14, *), same, name != next, window != nil, cellOwner?.isEnabled != false,
      !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
    {
      // The press that changes the glyph has hidden this view.
      isHidden = false
      setSymbolImage(glyph, contentTransition: .replace)
    } else if !same || name != next || value != level
      || image?.symbolConfiguration != glyph.symbolConfiguration
    {
      image = glyph
    }
    (name, owner, value) = (next, identity, level)
  }
}

@MainActor func macReplacingSymbol(
  _ parent: NSView, _ cell: NSButtonCell?, _ image: NSImage?, _ name: String?,
  _ id: UInt32, _ generation: UInt32, _ tint: NSColor?, value: UInt32 = 0
) -> Bool {
  let current = parent.subviews.first { $0 is ReplacingSymbol } as? ReplacingSymbol
  guard let image, let name else {
    current?.removeFromSuperview()
    return false
  }
  let view = current ?? ReplacingSymbol()
  if current == nil {
    view.cellOwner = cell
    view.imageScaling = .scaleProportionallyUpOrDown
    parent.addSubview(view)
  }
  if view.userInterfaceLayoutDirection != parent.userInterfaceLayoutDirection {
    view.userInterfaceLayoutDirection = parent.userInterfaceLayoutDirection
  }
  if cell == nil, view.contentTintColor != tint { view.contentTintColor = tint }
  view.show(image, name, (id, generation), value)
  view.place()
  return true
}

@MainActor func drawMacButtonCell(_ face: MacButtonFace) {
  let cell = face.cell
  func draw() { cell.draw(withFrame: face.bounds, in: face) }
  guard let glyph = cell.image,
    let view = face.subviews.first(where: { $0 is ReplacingSymbol }) as? ReplacingSymbol
  else { return draw() }
  view.isHidden = cell.isHighlighted || !cell.isEnabled
  if view.isHidden { return draw() }
  view.place()
  func room(_ fill: @escaping (NSRect) -> Void) -> NSImage {
    let image = NSImage(size: glyph.size, flipped: false) { rect in
      fill(rect)
      return true
    }
    (image.alignmentRect, image.isTemplate) = (glyph.alignmentRect, true)
    return image
  }
  // AppKit chooses the ink from the bezel. Draw one pixel of a solid symbol to read it.
  cell.image = room { $0.fill() }
  let pixel = macDrawBitmap(CGSize(width: 1, height: 1), 1) { context in
    context.translateBy(x: -view.frame.midX, y: -view.frame.midY)
    draw()
  }
  let ink = pixel.flatMap { NSBitmapImageRep(cgImage: $0).colorAt(x: 0, y: 0) }
  if view.contentTintColor != ink { view.contentTintColor = ink }
  // The view shows the glyph, so the cell keeps only its room.
  cell.image = room { _ in }
  draw()
  cell.image = glyph
}
