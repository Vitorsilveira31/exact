import CoreText

#if canImport(UIKit)
  import UIKit
  typealias RunFont = UIFont
  typealias RunView = UIView
  typealias RunLabel = UILabel
#else
  import AppKit
  typealias RunFont = NSFont
  typealias RunView = NSView
  typealias RunLabel = SceneTextView
#endif

private let runSymbolKey = NSAttributedString.Key("ExactRunSymbol")

/// The one character of a symbol in a paragraph, whose room is as wide as the symbol.
func symbolText(_: UInt32) -> String { "\u{2060}" }

func isRunSymbol(_ node: ExactSceneNode) -> Bool { node.kind == SceneKind.image.rawValue }

func markSymbol(_ attributes: inout [NSAttributedString.Key: Any], _ id: UInt32?) {
  guard let id else { return }
  attributes[runSymbolKey] = id
  // Copied text leaves this character out, as it does the signs beside it.
  attributes[runRoomKey] = true
}

/// The scene has no box for a symbol. Its view keeps the place that the paragraph gave it.
@MainActor func runFrame(_ view: RunView, _ box: CGRect) -> CGRect {
  guard box.size == .zero, view is SceneImageView, view.superview is RunLabel else { return box }
  // A new or a reused view has no place yet.
  for label in sequence(first: view, next: { $0.superview }).dropFirst() {
    guard let label = label as? RunLabel else { break }
    symbolsChanged(label)
  }
  return view.frame
}

@MainActor func symbolsChanged(_ paragraph: RunLabel) {
  #if canImport(UIKit)
    paragraph.setNeedsLayout()
  #else
    paragraph.needsLayout = true
  #endif
}

/// Moves the view of each symbol to its room, with its lower edge on the baseline as CSS aligns an
/// inline image (CSS 2.2 §10.8). `places` gives the parts of a run in the lines that show.
@MainActor func laySymbols(
  _ paragraph: RunView, _ text: NSAttributedString,
  _ places: (NSAttributedString.Key, UInt32, NSRange) -> [CGRect]
) {
  text.enumerateAttribute(runSymbolKey, in: NSRange(location: 0, length: text.length)) {
    value, range, _ in
    guard let id = value as? UInt32, let view = symbolView(paragraph, id) else { return }
    // The sign in front of the symbol has its room.
    let marks = text.attributes(at: range.location, effectiveRange: nil)
    guard let room = marks[runRoomKey] as? RunRoom else { return }
    let sign = places(runSymbolKey, id, range).reduce(CGRect.null) { $0.union($1) }
    let (width, height, before) = (
      CGFloat(room.width), CGFloat(room.height), CGFloat(room.before)
    )
    // A symbol in a hidden line or behind an ellipsis stands out of sight.
    var frame = CGRect(x: -10_000, y: 0, width: width, height: height)
    if !sign.isEmpty, let font = marks[.font] as? RunFont {
      let style = marks[.paragraphStyle] as? NSParagraphStyle
      let rtl = style?.baseWritingDirection == .rightToLeft
      frame.origin = CGPoint(
        x: rtl ? sign.maxX - before : sign.minX + before - width,
        y: sign.maxY + font.descender - height)
    }
    frame = paragraph.convert(frame, to: view.superview)
    if view.frame != frame { view.frame = frame }
  }
}

@MainActor private func symbolView(_ paragraph: RunView, _ id: UInt32) -> RunView? {
  #if canImport(UIKit)
    return paragraph.viewWithTag(Int(id))
  #else
    var stack = paragraph.subviews
    while let view = stack.popLast() {
      if (view as? SceneImageView)?.nodeId == id { return view }
      stack.append(contentsOf: view.subviews)
    }
    return nil
  #endif
}
