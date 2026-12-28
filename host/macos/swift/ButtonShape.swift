/// AppKit reads borderShape from the drawing view. The cell alone forgets the shape.
class MacShapedCell: MacRoleCell {
  var corner: UInt32 = 0

  @available(macOS 26.0, *)
  func button(_ frame: NSRect, in view: NSView) -> NSButton? {
    guard isBordered, corner >= 2, corner <= 5 else { return nil }
    let button = NSButton(frame: frame)
    button.cell = self
    button.appearance = view.effectiveAppearance
    button.borderShape = corner == 5 ? .capsule : .roundedRectangle
    return button
  }

  override func draw(withFrame frame: NSRect, in view: NSView) {
    if #available(macOS 26.0, *), let button = button(frame, in: view) {
      NSGraphicsContext.saveGraphicsState()
      defer { NSGraphicsContext.restoreGraphicsState() }
      if let graphics = NSGraphicsContext.current, !graphics.isFlipped {
        let context = graphics.cgContext
        context.translateBy(x: 0, y: frame.minY + frame.maxY)
        context.scaleBy(x: 1, y: -1)
        NSGraphicsContext.current = NSGraphicsContext(cgContext: context, flipped: true)
      }
      super.draw(withFrame: frame, in: button)
    } else {
      super.draw(withFrame: frame, in: view)
    }
  }
}

@MainActor func macButtonFocus(_ face: MacButtonFace) -> Bool {
  guard #available(macOS 26.0, *), let cell = face.cell as? MacShapedCell,
    let button = cell.button(face.bounds, in: face)
  else { return false }
  button.drawFocusRingMask()
  return true
}

@MainActor func macButtonShape(
  _ face: MacButtonFace, _ snapshot: Snapshot, _ id: UInt32
) {
  guard #available(macOS 26.0, *), let cell = face.cell as? MacShapedCell else { return }
  let row: ExactSceneButtonFace? = snapshot.row(id, .buttonface)
  let corner = row?.corner_style ?? 0
  guard cell.corner != corner else { return }
  cell.corner = corner
  face.invalidateDisplay()
  face.superview?.noteFocusRingMaskChanged()
}
