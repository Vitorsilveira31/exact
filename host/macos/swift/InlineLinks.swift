import AppKit

// Recycled labels can share a bitmap. Keep the geometry of links and of other elements that a
// paragraph marks with the receiving view.
struct MacInlineHits {
  private var size = CGSize.zero
  private var marked: [NSAttributedString.Key: [(CGRect, UInt32)]] = [:]

  @MainActor mutating func layout(
    _ view: SceneTextView, _ key: NSAttributedString.Key = MacInlineRuns.linkKey
  ) -> [(CGRect, UInt32)] {
    if size != view.bounds.size {
      size = view.bounds.size
      marked.removeAll(keepingCapacity: true)
    }
    if let known = marked[key] { return known }
    var fragments: [(CGRect, UInt32)] = []
    defer { marked[key] = fragments }
    guard let label = view.label, key != MacInlineRuns.linkKey || label.runs.hasLinks
    else { return [] }
    let content = label.contentRect(view.bounds)
    let text = view.readerText(label)
    let (lines, origins) = view.textLines(label, text)
    let shortened = view.truncates(label, lines, origins.count) ? origins.indices.last : nil
    func add(_ rect: CGRect, _ id: UInt32) {
      let visible = rect.intersection(content)
      if !visible.isEmpty { fragments.append((visible, id)) }
    }
    for (i, origin) in origins.enumerated() {
      if i == shortened {
        view.shortenedRuns(text, lines, i, label, key) { x, attrs, _ in
          guard let id = attrs[key] as? UInt32, let font = attrs[.font] as? NSFont
          else { return }
          add(
            CGRect(
              x: x.lowerBound, y: origin.y - font.ascender, width: x.upperBound - x.lowerBound,
              height: font.ascender - font.descender), id)
        }
        continue
      }
      for run in CTLineGetGlyphRuns(lines[i]) as! [CTRun] where CTRunGetGlyphCount(run) > 0 {
        let attrs = CTRunGetAttributes(run) as NSDictionary
        guard let id = attrs[key] as? UInt32 else { continue }
        var start = CGPoint.zero
        CTRunGetPositions(run, CFRange(location: 0, length: 1), &start)
        var ascent: CGFloat = 0
        var descent: CGFloat = 0
        let width = CTRunGetTypographicBounds(run, CFRange(), &ascent, &descent, nil)
        add(
          CGRect(
            x: origin.x + start.x, y: origin.y - ascent, width: width, height: ascent + descent), id
        )
      }
    }
    return fragments
  }

  @MainActor mutating func link(in view: SceneTextView, at point: NSPoint) -> SceneLinkTextView? {
    guard view.label?.runs.joined != nil, !view.isHidden, view.frame.contains(point)
    else { return nil }
    let local = view.convert(point, from: view.superview)
    guard let (_, id) = layout(view).first(where: { $0.0.contains(local) }) else { return nil }
    return Self.link(id, in: view)
  }

  @MainActor static func link(_ id: UInt32, in view: NSView) -> SceneLinkTextView? {
    var stack = view.subviews
    while let child = stack.popLast() {
      if let link = child as? SceneLinkTextView, link.nodeId == id {
        return link.isDisabled || link.pointerEventsNone || link.isHiddenOrHasHiddenAncestor
          ? nil : link
      }
      stack.append(contentsOf: child.subviews)
    }
    return nil
  }
}

// A plan with a shaped paragraph links the concrete overload.
@inline(__always) private func glyphLinkParts<T: NSView>(_: T) -> [(CGRect, UInt32)]? { nil }

extension SceneLinkTextView {
  // A paragraph draws its links. Each link has a control but no layout box.
  private func fragments(_ visit: (NSView, NSRect) -> Void) -> (NSView, NSRect)? {
    guard bounds.isEmpty, !isHiddenOrHasHiddenAncestor else { return nil }
    var parent = superview
    while let view = parent {
      let label = view as? SceneTextView
      guard let parts = label.map({ $0.inlineHits.layout($0) }) ?? glyphLinkParts(view) else {
        break
      }
      var frame = NSRect.null
      for (rect, id) in parts where id == nodeId && !rect.isEmpty {
        frame = frame.union(rect)
        visit(view, rect)
      }
      if !frame.isNull { return (view, frame) }
      parent = view.superview
    }
    return nil
  }

  var inlineBox: (NSView, NSRect)? { fragments { _, _ in } }

  override var focusRingMaskBounds: NSRect {
    guard let (view, rect) = inlineBox else { return super.focusRingMaskBounds }
    return convert(rect, from: view)
  }

  override func drawFocusRingMask() {
    guard bounds.isEmpty else { return super.drawFocusRingMask() }
    _ = fragments { view, rect in
      NSBezierPath(roundedRect: convert(rect, from: view), xRadius: 2, yRadius: 2).fill()
    }
  }

  override func accessibilityFrame() -> NSRect {
    guard let window, let (view, rect) = inlineBox else { return super.accessibilityFrame() }
    return window.convertToScreen(view.convert(rect, to: nil))
  }
}

extension SceneTextView {
  override func accessibilityChildrenInNavigationOrder() -> [NSAccessibilityElementProtocol]? {
    // Sorting by frame moves zero-size text siblings ahead of their link.
    guard label?.runs.hasLinks == true else {
      return super.accessibilityChildrenInNavigationOrder()
    }
    return accessibilityChildren() as? [NSAccessibilityElementProtocol]
  }
}
