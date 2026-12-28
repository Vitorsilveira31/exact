import AppKit

/// The placeholder of a text area is a label over its text.
private final class MacSmoothLabel: MacPlaceholderLabel {
  override class var cellClass: AnyClass? {
    get { Cell.self }
    set {}
  }

  private final class Cell: NSTextFieldCell {
    override func drawInterior(withFrame rect: NSRect, in view: NSView) {
      smoothMacCell(view.superview)
      super.drawInterior(withFrame: rect, in: view)
    }
  }
}

@MainActor func macPlaceholderLabel() -> NSTextField { MacSmoothLabel(labelWithString: "") }

@MainActor private func macFieldSmoothing(_ view: NSView?) -> MacSmoothing {
  guard let field = view as? any MacDraftEditor, let snapshot = field.host?.snapshot else {
    return MacSmoothing()
  }
  return MacSmoothing(snapshot, field.nodeId)
}

@MainActor func smoothMacCell(_ field: NSView?) {
  macFieldSmoothing(field).apply(to: NSGraphicsContext.current?.cgContext)
}

/// The window shares one editor among its fields, so a field that ends editing passes nil.
@MainActor func smoothMacEditor(_ field: NSView?, _ editor: NSText?) {
  if let editor = editor as? NSTextView { macFieldSmoothing(field).apply(to: editor) }
}
