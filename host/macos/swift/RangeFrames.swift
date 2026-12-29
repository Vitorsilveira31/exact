import AppKit

typealias PlatformFont = NSFont

extension SessionView {
  /// Where a field draws `range` of its text, from the top left of this view.
  func rangeFrame(_ id: UInt32, _ generation: UInt32, _ range: NSRange) -> CGRect? {
    guard !retired, snapshot?.node(id)?.generation == generation, let own = window,
      let view = appSearchField(self, id) ?? views[id], !view.isHiddenOrHasHiddenAncestor,
      let other = view.window
    else { return nil }
    let source: NSView
    let box: CGRect?
    if let area = (view as? SceneTextAreaScroll)?.documentView as? SceneTextAreaView {
      source = area
      box = area.editorRange(forSourceRange: range).flatMap(area.frame(of:))
    } else if let field = view as? MacSingleLine, !(field.cell is NSSecureTextFieldCell) {
      source = field.activeEditor ?? field
      box = field.activeEditor?.frame(of: range) ?? field.frame(ofIdle: range)
    } else {
      return nil
    }
    guard let box else { return nil }
    if other === own { return source.convert(box, to: self) }
    let screen = other.convertToScreen(source.convert(box, to: nil))
    return convert(own.convertFromScreen(screen), from: nil)
  }
}

extension NSTextView {
  fileprivate func frame(of range: NSRange) -> CGRect? {
    guard let text = textStorage, NSMaxRange(range) <= text.length else { return nil }
    guard let layout = textLayoutManager else { return oldFrame(of: range) }
    let box = layout.frame(of: range) { at in
      at < text.length ? text.attribute(.font, at: at, effectiveRange: nil) as? NSFont : self.font
    }
    let origin = textContainerOrigin
    return box?.offsetBy(dx: origin.x, dy: origin.y)
  }

  /// A field editor that lays out its line with an `NSLayoutManager`.
  private func oldFrame(of range: NSRange) -> CGRect? {
    guard isFieldEditor, let window else { return nil }
    let screen = firstRect(forCharacterRange: range, actualRange: nil)
    var box = convert(window.convertFromScreen(screen), from: nil)
    if range.length == 0 { box.size.width = 0 }
    return box
  }
}
