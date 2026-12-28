import UIKit

@MainActor func textAreaEdited(_ area: SceneTextArea) {
  (area as? DecoratedTextArea)?.edited()
}

/// TextKit discards rendering attributes as it lays out edited fragments.
/// Restore paint there without editing the backing string or typing attributes.
class DecoratedTextArea: DecoratedTextAreaBase {
  private var spans: [ExactSceneFieldSpan] = []
  private var installed = false
  var composition: CFRunLoopObserver? { FieldPaintCompletion.observer(self) }
  private var appliedWire = ""
  private var textChanged = false

  fileprivate func edited() {
    textChanged = true
    if !spans.isEmpty && markedTextRange != nil { applyDecorations() }
  }

  override var text: String! {
    didSet {
      textChanged = true
      applyDecorations()
    }
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    if !spans.isEmpty && markedTextRange != nil { applyDecorations() }
  }

  override func textInputResetRecycled() {
    if let layout = textLayoutManager { clearDecorations(layout) }
    super.textInputResetRecycled()
  }

  private func clearDecorations(_ layout: NSTextLayoutManager) {
    guard !spans.isEmpty else { return }
    appliedWire = ""
    spans = []
    // TextKit moves rendering attributes with edits, even in untouched paragraphs.
    layout.invalidateRenderingAttributes(for: layout.documentRange)
  }

  func applyDecorations() {
    guard composition == nil, let layout = textLayoutManager,
      let host = textInputHost, let scene = host.snapshot, let id = UInt32(exactly: tag),
      host.views[id] === self
    else { return }
    let wire = stringBytes {
      exact_snapshot_side_text(scene.raw, SceneTable.fielddecorations.rawValue, UInt64(id), $0)
    }
    if markedTextRange != nil {
      guard !spans.isEmpty || !wire.isEmpty else { return }
      clearDecorations(layout)
      FieldPaintCompletion.watch(
        self, marked: { $0.markedTextRange != nil }, repaint: { $0.applyDecorations() })
      return
    }
    defer { textChanged = false }
    if wire == appliedWire {
      guard textChanged, !spans.isEmpty else { return }
      layout.invalidateRenderingAttributes(for: layout.documentRange)
      paint(layout, in: nil)
      return
    }
    guard let decoded = fieldSpans(wire) else {
      host.refuse("Invalid field decoration spans")
      return
    }
    clearDecorations(layout)
    appliedWire = wire
    spans = decoded
    if !installed {
      installed = true
      let validate = layout.renderingAttributesValidator
      layout.renderingAttributesValidator = { [weak self] manager, fragment in
        validate?(manager, fragment)
        self?.paint(manager, in: fragment.rangeInElement)
      }
    }
    paint(layout, in: nil)
  }

  private func paint(_ layout: NSTextLayoutManager, in fragment: NSTextRange?) {
    guard markedTextRange == nil else { return }
    layout.paintField(spans, textStorage.length, fragment, controlColour)
  }
}
