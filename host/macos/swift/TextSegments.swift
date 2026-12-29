import AppKit

func macTextSegments(
  _ editor: NSTextView, _ range: NSRange, _ host: NSView, firstVisible: Bool = false
) -> [NSRect] {
  guard !editor.isHiddenOrHasHiddenAncestor, editor.window != nil,
    let layout = editor.textLayoutManager, let content = layout.textContentManager,
    let start = content.location(content.documentRange.location, offsetBy: range.location),
    let end = content.location(start, offsetBy: range.length),
    var span = NSTextRange(location: start, end: end)
  else { return [] }
  // Scrolling or reflow can move the range into view before the viewport catches up.
  if firstVisible {
    layout.ensureLayout(for: span)
  } else if let viewport = layout.textViewportLayoutController.viewportRange,
    !viewport.contains(span)
  {
    guard let clip = span.intersection(viewport), !clip.isEmpty else { return [] }
    span = clip
  }
  let origin = editor.textContainerOrigin
  let visible = editor.visibleRect
  var rects = [NSRect]()
  layout.enumerateTextSegments(in: span, type: .selection, options: [.rangeNotRequired]) {
    _, line, _, _ in
    let box = line.offsetBy(dx: origin.x, dy: origin.y)
    guard box.height > 0, visible.intersects(box.insetBy(dx: -0.5, dy: 0)) else { return true }
    if firstVisible {
      let clipped = box.intersection(visible)
      guard !clipped.isEmpty else { return true }
      rects.append(editor.convert(clipped, to: host))
      return false
    }
    guard rects.count < 256 else {
      rects = []
      return false
    }
    rects.append(editor.convert(box, to: host))
    return true
  }
  return rects
}
