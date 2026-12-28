import AppKit

private let hoverKey = NSAttributedString.Key("MacInlineHover")

func markHover(_ attributes: inout [NSAttributedString.Key: Any], _ element: UInt32?) {
  if let element { attributes[hoverKey] = element }
}

/// The nearest element around a run of the paragraph that hears the pointer.
@MainActor func hoveredElement(
  _ snapshot: Snapshot, _ run: UInt32, in paragraph: UInt32
) -> UInt32? {
  var at = run
  while at != paragraph, let node = snapshot.node(at) {
    if node.flags & SceneFlag.nativeHover != 0 { return at }
    guard let parent = UInt32(exactly: snapshot.parent(at)) else { return nil }
    at = parent
  }
  return nil
}

/// The element of a paragraph under the pointer, which has no view with a size.
struct MacHoverRun {
  let element: UInt32
  fileprivate let view: SceneTextView, line: NSRect, parts: [(CGRect, UInt32)]

  /// The part of an element in the line under the pointer, in the window.
  @MainActor func box(_ id: UInt32, _ snapshot: Snapshot) -> NSRect? {
    var box = parts.reduce(NSRect.null) { box, part in
      guard part.0.minY < line.maxY, part.0.maxY > line.minY else { return box }
      let around = sequence(first: part.1) { UInt32(exactly: snapshot.parent($0)) }
      return around.contains(id) ? box.union(part.0) : box
    }
    guard !box.isNull else { return nil }
    if let edges: ExactScenePaint = snapshot.row(id, .paint) {
      box.origin.y -= CGFloat(edges.top)
      box.size.height += CGFloat(edges.top + edges.bottom)
    }
    return view.convert(box, to: nil)
  }
}

/// Text lets the pointer through, except over such an element.
@MainActor func hoverHit(_ view: SceneTextView, _ point: NSPoint) -> Bool {
  guard !view.isHidden, view.frame.contains(point) else { return false }
  let at = view.convert(point, from: view.superview)
  return view.inlineHits.layout(view, hoverKey).contains { $0.0.contains(at) }
}

@MainActor func macHoverRun(_ hit: NSView, _ point: NSPoint) -> MacHoverRun? {
  let views = sequence(first: hit) { $0.superview }
  guard let view = views.lazy.compactMap({ $0 as? SceneTextView }).first else { return nil }
  let parts = view.inlineHits.layout(view, hoverKey)
  let at = view.convert(point, from: nil)
  guard let (line, element) = parts.first(where: { $0.0.contains(at) }) else { return nil }
  return MacHoverRun(element: element, view: view, line: line, parts: parts)
}
