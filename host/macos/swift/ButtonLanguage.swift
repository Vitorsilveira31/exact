let macosHasLanguages = true

/// Sets the title of a native button in the language of its caption.
@MainActor func showLanguage(_ face: MacButtonFace, _ scene: Snapshot, _ caption: UInt32) {
  let (cell, language) = (face.cell, textLanguage(scene, caption))
  let title = cell.attributedTitle
  guard shownLanguage(title) != language else { return }
  let text = NSMutableAttributedString(string: title.string)
  title.enumerateAttributes(in: NSRange(location: 0, length: title.length)) { old, range, _ in
    var attributes = old
    markLanguage(&attributes, language)
    // A plain title takes the colour that AppKit picks for the bezel.
    if face.titleInk == nil { attributes[.foregroundColor] = nil }
    text.setAttributes(attributes, range: range)
  }
  cell.attributedTitle = text
  // The characters of another language can be taller.
  if cell.image == nil { face.fitBezel() }
  face.invalidateDisplay()
}
