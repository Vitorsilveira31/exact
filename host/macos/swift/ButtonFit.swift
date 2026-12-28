import AppKit

/// AppKit shrinks no title. This cell draws one that is too wide at the largest size that fits.
private final class MacFitCell: MacShapedCell {
  /// The smallest share of its font size that the title shrinks to, or 0 for a title that keeps it.
  var scale: CGFloat = 0

  override func drawTitle(
    _ title: NSAttributedString, withFrame frame: NSRect, in view: NSView
  ) -> NSRect {
    guard scale > 0, let small = shrunk(title, to: frame.width) else {
      return super.drawTitle(title, withFrame: frame, in: view)
    }
    let spare = frame.height - small.size().height
    return super.drawTitle(small, withFrame: frame.insetBy(dx: 0, dy: spare / 2), in: view)
  }

  /// A font has more room between its letters at a small size, so a size in proportion to the
  /// width can still be too wide. Each step starts from the one before and ends on 1/64 point.
  private func shrunk(_ title: NSAttributedString, to room: CGFloat) -> NSAttributedString? {
    guard let font, room > 0 else { return nil }
    let own = font.pointSize
    let least = own * scale
    var (size, text) = (own, title)
    while size > least {
      let width = text.size().width
      guard width > room else { break }
      size = max(least, (size * room / width * 64 - 0.5).rounded(.down) / 64)
      text = resized(title, by: size / own)
    }
    return size < own ? text : nil
  }

  private func resized(_ title: NSAttributedString, by share: CGFloat) -> NSAttributedString {
    let text = NSMutableAttributedString(attributedString: title)
    let all = NSRange(location: 0, length: text.length)
    title.enumerateAttribute(.font, in: all) { font, range, _ in
      guard let font = font as? NSFont else { return }
      let small = NSFont(descriptor: font.fontDescriptor, size: font.pointSize * share) ?? font
      text.addAttribute(.font, value: small, range: range)
    }
    return text
  }
}

func newMacButtonCell() -> NSButtonCell { MacFitCell(textCell: "") }

@MainActor func shrinkMacTitle(_ face: MacButtonFace, _ snapshot: Snapshot, _ id: UInt32) {
  let row: ExactSceneButtonFace? = snapshot.row(id, .buttonface)
  let scale = CGFloat(row?.title_scale ?? 0)
  guard let cell = face.cell as? MacFitCell, cell.scale != scale else { return }
  cell.scale = scale
  face.invalidateDisplay()
}
