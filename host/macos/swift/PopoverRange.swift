func macPopoverEditor(_ view: NSView) -> NSTextView? {
  if let scroll = view as? NSScrollView { return scroll.documentView as? NSTextView }
  // The window lends a field editor to one control at a time.
  return (view as? NSTextField)?.currentEditor() as? NSTextView
}

func macPopoverFragment(_ source: NSView, _ rect: CGRect, _ surface: NSView) -> CGRect? {
  guard !(source is NSSecureTextField), let start = Int(exactly: rect.origin.x),
    let end = Int(exactly: rect.origin.y), start >= 0, end > start
  else { return nil }
  let editor = macPopoverEditor(source)
  let field = source as? NSTextField
  guard let value = (editor?.string ?? field?.stringValue) as NSString?, end <= value.length,
    !CFStringIsSurrogateLowCharacter(value.character(at: start)),
    end == value.length || !CFStringIsSurrogateLowCharacter(value.character(at: end))
  else { return nil }
  let range = NSRange(location: start, length: end - start)
  if let editor, editor.textLayoutManager != nil {
    return macTextSegments(editor, range, surface, firstVisible: true).first
  }
  let local: CGRect
  if let editor, editor.isFieldEditor, let window = editor.window {
    let screen = editor.firstRect(forCharacterRange: range, actualRange: nil)
    local = source.convert(window.convertFromScreen(screen), from: nil)
  } else if let idle = field?.frame(ofIdle: range) {
    local = idle
  } else {
    return nil
  }
  let part = local.intersection(source.bounds).intersection(source.visibleRect)
  return part.isEmpty ? nil : source.convert(part, to: surface)
}
