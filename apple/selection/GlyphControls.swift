import UIKit

@MainActor func isGlyphText(_ view: UIView?) -> Bool { view is GlyphTextView }

@MainActor func layGlyphControls(_ view: GlyphTextView) {
  _ = placeControls(view) {
    view.host?.snapshot?.glyphControls(UInt32(view.tag), view.document) ?? []
  }
}
