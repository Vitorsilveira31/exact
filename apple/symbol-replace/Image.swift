import UIKit

/// The normal update chooses the final configuration and reports its size.
/// Replay just the change of glyph on the same image view.
@MainActor func symbolReplacement(
  _ view: UIImageView?, from old: String, to new: String
) -> (() -> Void)? {
  guard #available(iOS 17, tvOS 17, *), old != new, let view, view.window != nil,
    let previous = view.image, previous.isSymbolImage, !UIAccessibility.isReduceMotionEnabled,
    symbolName(old) != symbolName(new)
  else { return nil }
  return {
    // A button that lost its symbol still has the old glyph in its unmounted image view.
    guard let next = view.image, next !== previous, next.isSymbolImage else { return }
    view.image = previous
    view.setSymbolImage(next, contentTransition: .replace)
  }
}

@MainActor func imageReplacement(
  _ view: SceneImageView, _ style: ExactSceneImageStyle?, _ source: String
) -> (() -> Void)? {
  guard (style?.symbol_rendering ?? 0) & 4 != 0, !view.renewed else { return nil }
  return symbolReplacement(view.symbolFace, from: view.symbolSource, to: source)
}
