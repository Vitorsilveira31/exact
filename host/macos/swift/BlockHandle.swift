// Linked only for a plan that sets `-exact-block-handles`.
extension MacMarkdownEditor {
  func showHandle(_ editor: MacMarkdownEditor) {
    guard let area = editor.area else { return }
    if editor.moves {
      area.addSubview(MacBlockHandle(editor, area))
    } else {
      area.subviews.first { $0 is MacBlockHandle }?.removeFromSuperview()
    }
  }
}

/// The room that the handle needs before the text. Layout measures a content-sized editor
/// with its authored padding, so the text of one stays in place.
@MainActor func blockGutter(_ area: SceneTextAreaView) -> CGFloat {
  let row: ExactSceneFieldHints? = area.host?.snapshot?.row(area.nodeId, .fieldhints)
  guard let row, area.isEditable, row.markdown & 4 != 0, row.content_sizing == 0 else { return 0 }
  return 28
}

/// Passes the pointer to the handle of the editor under it. The session tracks the pointer for
/// every view (LLP 1252 D3).
@MainActor final class MacBlockHover {
  private weak var handle: MacBlockHandle?

  /// Returns the cursor when the hit is the handle.
  @discardableResult func move(_ hit: NSView?, _ point: NSPoint = .zero) -> NSCursor? {
    let editor = hit?.enclosingScrollView?.documentView
    let next = editor?.subviews.lazy.compactMap { $0 as? MacBlockHandle }.first
    if handle !== next { handle?.hover(nil) }
    handle = next
    next?.hover(point)
    return hit is MacBlockHandle ? .openHand : nil
  }
}

/// A handle beside the first line of the block under the pointer, or at the caret of the focused
/// editor. It never takes the focus, so composition and completion go on while the pointer passes.
/// VoiceOver and the keyboard have the same moves in the editor's actions and text menu.
@MainActor final class MacBlockHandle: NSView {
  private weak var editor: MacMarkdownEditor?
  private weak var area: SceneTextAreaView?
  /// The blocks of the current text, or nil after an edit.
  private var blocks: [NSRange]?
  private var hovered: Int?
  private var shown: Int?
  private var pending = false

  private enum Release {
    case click
    case gap(Int)
    case cancelled
  }

  init(_ editor: MacMarkdownEditor, _ area: SceneTextAreaView) {
    self.editor = editor
    self.area = area
    super.init(frame: NSRect(x: 2, y: 0, width: 24, height: 24))
    isHidden = true
    setAccessibilityElement(false)
    toolTip = "Move Block"
    let center = NotificationCenter.default
    center.addObserver(
      self, selector: #selector(edited), name: NSTextStorage.didProcessEditingNotification,
      object: area.textStorage)
    for name in [NSTextView.didChangeSelectionNotification, NSView.frameDidChangeNotification] {
      center.addObserver(self, selector: #selector(update), name: name, object: area)
    }
    update()
  }

  required init?(coder: NSCoder) {
    preconditionFailure("create MacBlockHandle programmatically")
  }

  override func draw(_ dirtyRect: NSRect) {
    NSColor.secondaryLabelColor.setFill()
    for dot in 0..<6 {
      let at = NSPoint(x: 8 + 5 * (dot % 2), y: 5 + 5 * (dot / 2))
      NSBezierPath(ovalIn: NSRect(origin: at, size: NSSize(width: 3, height: 3))).fill()
    }
  }

  // The marks of a repaint move no block, but can change the height of a line.
  @objc private func edited(_ notification: Notification) {
    let storage = notification.object as? NSTextStorage
    if storage?.editedMask.contains(.editedCharacters) != false {
      (blocks, hovered, shown) = (nil, nil, nil)
    }
    update()
  }

  // Selection, text and layout change together. Place the handle once, after all of them.
  @objc private func update() {
    guard !pending else { return }
    pending = true
    DispatchQueue.main.async { [weak self] in
      self?.pending = false
      self?.place()
    }
  }

  /// The pointer in its window, or nil once it left the editor.
  func hover(_ pointer: NSPoint?) {
    hovered = pointer.flatMap { at in writable.flatMap { block(at: $0.convert(at, from: nil).y) } }
    place()
  }

  private var writable: SceneTextAreaView? {
    guard let area, window != nil, area.isEditable, !area.hasMarkedText(), !area.writingValue
    else { return nil }
    return area
  }

  private func place() {
    shown = nil
    if let area = writable, let blocks = ranges() {
      let caret = area.window?.firstResponder === area ? area.selectedRange() : nil
      shown =
        hovered
        ?? caret.flatMap { caret in
          blocks.firstIndex { $0.location <= caret.location && NSMaxRange(caret) <= NSMaxRange($0) }
        }
    }
    let line = shown.flatMap(firstLine)
    if let line { setFrameOrigin(NSPoint(x: 2, y: max(0, line.midY - 12))) }
    isHidden = line == nil
  }

  private func ranges() -> [NSRange]? {
    if blocks == nil, let source = area?.string {
      let bytes = source.utf8.count
      let found = readMarkdown(source.withCString { exact_mac_markdown_blocks($0, bytes) })
      let pairs = found?["blocks"] as? [[Int]] ?? []
      blocks = pairs.map { NSRange(location: $0[0], length: $0[1] - $0[0]) }
    }
    return blocks
  }

  /// The laid out paragraph at an offset, in the coordinates of the text area.
  private func paragraph(_ offset: Int) -> (box: NSRect, firstLine: NSRect)? {
    guard let area, let layout = area.textLayoutManager, let content = layout.textContentManager,
      let at = content.location(content.documentRange.location, offsetBy: offset),
      let found = layout.textLayoutFragment(for: at)
    else { return nil }
    layout.ensureLayout(for: found.rangeInElement)
    let origin = area.textContainerOrigin
    let box = found.layoutFragmentFrame.offsetBy(dx: origin.x, dy: origin.y)
    let line = found.textLineFragments.first?.typographicBounds ?? .zero
    return (box, line.offsetBy(dx: box.minX, dy: box.minY))
  }

  private func firstLine(_ block: Int) -> NSRect? {
    ranges().flatMap { paragraph($0[block].location)?.firstLine }
  }

  /// The last block that starts at or above a height. The space below a block belongs to it.
  private func block(at y: CGFloat) -> Int? {
    guard let blocks = ranges(), !blocks.isEmpty else { return nil }
    var (low, high) = (1, blocks.count)
    while low < high {
      let middle = (low + high) / 2
      if let line = firstLine(middle), line.minY <= y { low = middle + 1 } else { high = middle }
    }
    return low - 1
  }

  /// The middle of the space before a block. The last gap is below the text.
  private func gapY(_ gap: Int, _ blocks: [NSRange]) -> CGFloat {
    let below = gap < blocks.count ? firstLine(gap)?.minY : nil
    let above = gap > 0 ? paragraph(max(0, NSMaxRange(blocks[gap - 1]) - 1))?.box.maxY : nil
    guard let below, let above else { return below ?? above ?? 0 }
    return (below + above) / 2
  }

  override func mouseDown(with event: NSEvent) {
    guard let area = writable, let blocks = ranges(), let index = shown else { return }
    let source = area.string
    let release = drag(from: event.locationInWindow, area, blocks, index)
    switch release {
    case .click: break
    case .gap(let gap) where gap != index && gap != index + 1: break
    default: return
    }
    // An action on focus can change the text.
    guard area.window?.makeFirstResponder(area) == true, writable != nil, area.string == source
    else { return }
    area.setSelectedRange(blocks[index])
    if case .gap(let gap) = release {
      editor?.moveBlock(.gap(gap))
    } else {
      editor?.moveMenu().popUp(
        positioning: nil, at: NSPoint(x: bounds.maxX, y: bounds.maxY), in: self)
    }
  }

  /// Follow the pointer until its button is up.
  private func drag(
    from start: NSPoint, _ area: SceneTextAreaView, _ blocks: [NSRange], _ index: Int
  ) -> Release {
    let line = NSView()
    line.wantsLayer = true
    line.layer?.backgroundColor = NSColor.controlAccentColor.cgColor
    var picture: NSView?
    var pointer = start
    var gap: Int?
    defer {
      if picture != nil { NSEvent.stopPeriodicEvents() }
      picture?.removeFromSuperview()
      line.removeFromSuperview()
      update()
    }
    let kinds: NSEvent.EventTypeMask = [.leftMouseDragged, .leftMouseUp, .keyDown, .periodic]
    while let event = NSApp.nextEvent(
      matching: kinds, until: .distantFuture, inMode: .eventTracking, dequeue: true)
    {
      // The app can change the text or the editor during a drag.
      guard writable === area, self.blocks == blocks else { return .cancelled }
      switch event.type {
      case .keyDown:
        if event.keyCode == 53 { return .cancelled }
        continue
      case .leftMouseUp: return picture == nil ? .click : gap.map(Release.gap) ?? .cancelled
      case .leftMouseDragged: pointer = event.locationInWindow
      default: break
      }
      if picture == nil {
        guard hypot(pointer.x - start.x, pointer.y - start.y) >= 4 else { continue }
        let copy = self.picture(of: blocks[index], in: area)
        area.addSubview(copy)
        area.addSubview(line)
        picture = copy
        NSEvent.startPeriodicEvents(afterDelay: 0, withPeriod: 1 / 60)
      }
      scroll(area, toward: pointer)
      let at = area.convert(pointer, from: nil)
      let visible = area.visibleRect
      picture?.setFrameOrigin(NSPoint(x: at.x + 12, y: at.y - 12))
      gap = visible.contains(at) ? nearestGap(at.y, blocks) : nil
      line.isHidden = gap == nil
      if let gap {
        let y = min(visible.maxY - 2, max(visible.minY, gapY(gap, blocks) - 1))
        line.frame = NSRect(x: visible.minX, y: y, width: visible.width, height: 2)
      }
    }
    return .cancelled
  }

  private func nearestGap(_ y: CGFloat, _ blocks: [NSRange]) -> Int? {
    block(at: y).map { at in
      abs(y - gapY(at, blocks)) <= abs(y - gapY(at + 1, blocks)) ? at : at + 1
    }
  }

  /// A drag near the top or bottom of the field scrolls it.
  private func scroll(_ area: SceneTextAreaView, toward pointer: NSPoint) {
    guard let clip = area.enclosingScrollView?.contentView else { return }
    let visible = area.visibleRect
    let at = area.convert(pointer, from: nil)
    guard visible.contains(at) else { return }
    let edge = min(32, visible.height / 2)
    let step = max(0, edge - visible.maxY + at.y) - max(0, edge + visible.minY - at.y)
    var to = clip.bounds
    to.origin.y += step / 2
    to = clip.constrainBoundsRect(to)
    guard step != 0, to.origin != clip.bounds.origin else { return }
    clip.scroll(to: to.origin)
    area.enclosingScrollView?.reflectScrolledClipView(clip)
  }

  /// What the field shows of a block.
  private func picture(of block: NSRange, in area: SceneTextAreaView) -> NSView {
    let top = paragraph(block.location)?.box.minY ?? 0
    let bottom = paragraph(max(block.location, NSMaxRange(block) - 1))?.box.maxY ?? top
    let left = area.textContainerOrigin.x
    let whole = NSRect(x: left, y: top, width: area.bounds.width - left, height: bottom - top)
    let shown = whole.intersection(area.visibleRect)
    let view = NSImageView(frame: NSRect(origin: .zero, size: shown.size))
    view.wantsLayer = true
    view.alphaValue = 0.85
    view.layer?.backgroundColor = NSColor.textBackgroundColor.cgColor
    guard !shown.isEmpty, let bitmap = area.bitmapImageRepForCachingDisplay(in: shown) else {
      return view
    }
    area.cacheDisplay(in: shown, to: bitmap)
    let image = NSImage(size: shown.size)
    image.addRepresentation(bitmap)
    view.image = image
    return view
  }
}
