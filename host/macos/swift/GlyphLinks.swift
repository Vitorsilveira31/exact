import AppKit

@MainActor func glyphLinkParts(_ view: NSView) -> [(CGRect, UInt32)]? {
  guard let view = view as? MacGlyphTextView else { return nil }
  return view.host?.snapshot?.glyphControls(view.paragraphId, view.document)
}

@MainActor func glyphLink(_ view: MacGlyphTextView, at point: NSPoint) -> NSView? {
  let parts = view.subviews.isEmpty ? nil : glyphLinkParts(view)
  return parts?.first { $0.0.contains(point) }.flatMap { MacInlineHits.link($0.1, in: view) }
}
