import AppKit

@MainActor func paintMacLine(
  _ field: some MacSingleLine, owner: SessionView? = nil, clear: Bool = false
) {
  if clear {
    paintMacField(field, field.activeEditor, owner: owner, clear: true)
    // AppKit still owns the cell until controlTextDidEndEditing returns.
    DispatchQueue.main.async { [weak field] in
      guard let field, field.currentEditor() == nil else { return }
      paintMacField(field, nil)
    }
    return
  }
  if !field.leavingFocus { paintMacField(field, field.activeEditor, owner: owner) }
}

/// A field editor belongs to the window. Remove our temporary paint before it changes owners.
@MainActor func paintMacField(
  _ field: any MacTextDraft, _ editor: NSTextView?, owner: SessionView? = nil, clear: Bool = false
) {
  if let editor { clearMacFieldPaint(editor) }
  guard !clear else { return }
  let id = field.nodeId
  guard let host = owner ?? field.host, let scene = host.snapshot else { return }
  let wire = scene.sideText(id, .fielddecorations)
  guard let spans = fieldSpans(wire) else {
    host.presentRefusal("Invalid field decoration spans")
    return
  }
  if let editor, !spans.isEmpty, editor.hasMarkedText() {
    FieldPaintCompletion.watch(
      editor, marked: { $0.hasMarkedText() },
      repaint: { [weak field] editor in
        guard let field else { return }
        if let line = field as? any MacSingleLine, line.activeEditor !== editor { return }
        paintMacField(field, editor)
      })
    return
  }
  let view = editor ?? (field as? NSView)
  let dark = view.flatMap(macAppearanceScope).map(macAppearanceIsDark) ?? host.isDarkAppearance
  func colour(_ day: UInt32, _ night: UInt32) -> NSColor { packedNSColor(dark ? night : day) }
  if let editor, let layout = editor.textLayoutManager {
    let key = unsafeBitCast(MacFieldPaint.self, to: UnsafeRawPointer.self)
    guard !spans.isEmpty else { return }
    let validate = layout.renderingAttributesValidator
    let paint = MacFieldPaint { $0.renderingAttributesValidator = validate }
    objc_setAssociatedObject(layout, key, paint, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    layout.renderingAttributesValidator = { [weak editor] manager, fragment in
      validate?(manager, fragment)
      guard let editor, !editor.hasMarkedText() else { return }
      manager.paintField(spans, editor.string.utf16.count, fragment.rangeInElement, colour)
    }
    layout.paintField(spans, editor.string.utf16.count, nil, colour)
  } else if let editor, editor.isFieldEditor, let layout = editor.layoutManager {
    let whole = NSRange(location: 0, length: editor.string.utf16.count)
    let marker = NSAttributedString.Key("ExactFieldPaint")
    guard !spans.isEmpty,
      macSameUTF8(editor.string, scene.text(id))
    else { return }
    for span in spans where NSMaxRange(span.range) <= whole.length {
      span.paint(colour) { key, value in
        layout.addTemporaryAttribute(key, value: value, forCharacterRange: span.range)
      }
    }
    layout.addTemporaryAttribute(marker, value: true, forCharacterRange: whole)
  } else if let line = field as? NSTextField {
    let current = line.attributedStringValue
    let marker = NSAttributedString.Key("ExactFieldPaint")
    guard current.length > 0,
      !spans.isEmpty || current.attribute(marker, at: 0, effectiveRange: nil) != nil
    else { return }
    let text = NSMutableAttributedString(attributedString: current)
    let whole = NSRange(location: 0, length: text.length)
    for key in [marker, .backgroundColor, .underlineStyle, .strikethroughStyle] {
      text.removeAttribute(key, range: whole)
    }
    text.addAttribute(.foregroundColor, value: line.textColor ?? .labelColor, range: whole)
    if !spans.isEmpty { text.addAttribute(marker, value: true, range: whole) }
    for span in spans where NSMaxRange(span.range) <= text.length {
      span.paint(colour) { key, value in text.addAttribute(key, value: value, range: span.range) }
    }
    if line.attributedStringValue != text { line.attributedStringValue = text }
  }
}

@MainActor private func clearMacFieldPaint(_ editor: NSTextView) {
  FieldPaintCompletion.cancel(editor)
  if let layout = editor.textLayoutManager {
    let key = unsafeBitCast(MacFieldPaint.self, to: UnsafeRawPointer.self)
    if let previous = objc_getAssociatedObject(layout, key) as? MacFieldPaint {
      previous.restore(layout)
      objc_setAssociatedObject(layout, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
      layout.invalidateRenderingAttributes(for: layout.documentRange)
    }
  } else if editor.isFieldEditor, let layout = editor.layoutManager {
    let whole = NSRange(location: 0, length: editor.string.utf16.count)
    let marker = NSAttributedString.Key("ExactFieldPaint")
    var index = 0
    while index < whole.length {
      var run = NSRange()
      let painted = layout.temporaryAttribute(marker, atCharacterIndex: index, effectiveRange: &run)
      if painted != nil {
        for key in [
          NSAttributedString.Key.foregroundColor, .backgroundColor, .underlineStyle,
          .strikethroughStyle,
        ] {
          layout.removeTemporaryAttribute(key, forCharacterRange: run)
        }
        layout.removeTemporaryAttribute(marker, forCharacterRange: run)
      }
      index = max(index + 1, NSMaxRange(run))
    }
  }
}

private final class MacFieldPaint {
  let restore: (NSTextLayoutManager) -> Void
  init(_ restore: @escaping (NSTextLayoutManager) -> Void) { self.restore = restore }
}
