import AppKit

/// The press on a pill (LLP 1045.000 D7). The text below draws the pill.
final class MacAtomControl: NSButton {
  private var pill: PressedPill?

  override init(frame: NSRect) {
    super.init(frame: frame)
    (title, isTransparent, target, action) = ("", true, self, #selector(pressed))
  }

  required init?(coder: NSCoder) { nil }

  /// Puts a control over each pill of a text. A pill that stays keeps its control, and with it the
  /// keyboard focus and a press that has begun.
  static func lay(_ pills: [PressedPill], over text: NSView, focus: Bool = true) {
    var held = of(text)
    var changed = false
    let host = (pills.first ?? held.first?.pill)?.host
    for pill in pills {
      let at = held.firstIndex { $0.pill?.source == pill.source }
      let control = at.map { held.remove(at: $0) } ?? MacAtomControl(frame: pill.frame)
      control.pill = pill
      if control.frame != pill.frame { control.frame = pill.frame }
      control.refusesFirstResponder = !focus
      control.setAccessibilityLabel(pill.name)
      control.setAccessibilityRole(pill.press.link ? .link : .button)
      if control.superview == nil {
        text.addSubview(control)
        changed = true
      }
    }
    for control in held { control.removeFromSuperview() }
    if focus, changed || !held.isEmpty { host?.keyViewLoopDirty = true }
  }

  /// The controls of a text in the order of its pills.
  static func of(_ text: NSView) -> [MacAtomControl] {
    text.subviews.compactMap { $0 as? MacAtomControl }
      .sorted { ($0.pill?.order ?? 0) < ($1.pill?.order ?? 0) }
  }

  @objc private func pressed() {
    guard let pill, let host = pill.host,
      let node = host.snapshot?.node(pill.press.node)
    else { return }
    var held: NSEvent.ModifierFlags = []
    if let event = NSApp.currentEvent, [.leftMouseUp, .keyDown].contains(event.type) {
      held = event.modifierFlags
    }
    let flags: [NSEvent.ModifierFlags] = [.shift, .control, .option, .command]
    let keys = flags.enumerated().reduce(0) {
      $0 | (held.contains($1.element) ? 1 << $1.offset : 0)
    }
    host.postAtomPress(node, pill.press.event(pill.source, keys))
  }

  override var canBecomeKeyView: Bool {
    !refusesFirstResponder && (isMacTabStop || super.canBecomeKeyView)
  }

  // Return presses a button and a link, Space only a button. AppKit's button ignores both while the
  // system's keyboard navigation is off.
  override func keyDown(with event: NSEvent) {
    let space = event.keyCode == 49
    if space, pill?.press.link == true {
      nextResponder?.keyDown(with: event)
      return
    }
    guard space || [36, 76].contains(event.keyCode), !event.isARepeat,
      event.modifierFlags.isDisjoint(with: [.command, .control])
    else { return super.keyDown(with: event) }
    performClick(nil)
  }

  override var focusRingMaskBounds: NSRect { bounds }
  override func drawFocusRingMask() {
    NSBezierPath(roundedRect: bounds, xRadius: 4, yRadius: 4).fill()
  }
}

extension SessionView {
  fileprivate func postAtomPress(_ node: ExactSceneNode, _ value: String) {
    guard !retired, let session, let snapshot else { return }
    flushPendingFocusOut()
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: node.node, generation: node.generation)
    let kind = SceneNativeEvent.atompress.rawValue
    if postAppNativeEvent(session, target, kind, value, snapshot) || !macCoreOffMain { take() }
  }
}

extension NSTextView {
  func frame(ofPillAt offset: Int) -> CGRect? {
    let origin = textContainerOrigin
    return textLayoutManager?.frame(ofPillAt: offset)?.offsetBy(dx: origin.x, dy: origin.y)
  }
}

extension SceneTextView {
  /// The pills of a paragraph that Core Text draws.
  fileprivate func drawnPills(_ label: MacLabel) -> [PressedPill] {
    let text = placeAtoms(readerText(label), self)
    let content = label.contentRect(bounds)
    let (lines, origins) = textLines(label, text)
    let shortened = truncates(label, lines, origins.count) ? origins.indices.last : nil
    var found: [PressedPill] = []
    func add(_ attributes: [NSAttributedString.Key: Any], _ x: CGFloat, _ baseline: CGFloat) {
      let pill = PressedPill(attributes, found.count) { pill in
        let box = pill.place(content.width)
        return CGRect(x: x, y: baseline - box.maxY, width: box.width, height: box.height)
          .intersection(content)
      }
      if let pill { found.append(pill) }
    }
    for (i, origin) in origins.enumerated() {
      if i == shortened {
        shortenedRuns(text, lines, i, label, AtomPress.key) { x, attributes, _ in
          add(attributes, x.lowerBound, origin.y)
        }
        continue
      }
      for run in CTLineGetGlyphRuns(lines[i]) as! [CTRun] where CTRunGetGlyphCount(run) > 0 {
        guard let attributes = CTRunGetAttributes(run) as? [NSAttributedString.Key: Any],
          attributes[AtomPress.key] != nil
        else { continue }
        var start = CGPoint.zero
        CTRunGetPositions(run, CFRange(location: 0, length: 1), &start)
        add(attributes, origin.x + start.x, origin.y)
      }
    }
    return found
  }

  override func accessibilityChildren() -> [Any]? {
    axHidden && !MacAtomControl.of(self).isEmpty ? [] : super.accessibilityChildren()
  }
}

/// Lays the controls over a paragraph's pills.
@MainActor func layAtoms(_ view: SceneTextView) {
  guard let label = view.label, label.runs.joined != nil else {
    return MacAtomControl.lay([], over: view)
  }
  guard let reader = MacParagraph.reader(view), let text = reader.textStorage else {
    return MacAtomControl.lay(view.drawnPills(label), over: view)
  }
  let pills = pressedPills(text) { range in
    reader.frame(ofPillAt: range.location).map {
      view.convert($0, from: reader).intersection(view.bounds)
    }
  }
  MacAtomControl.lay(pills, over: view)
}

/// The pills can move or go in a paragraph that keeps its size.
@MainActor func atomsChanged(_ view: SceneTextView) { view.needsLayout = true }

/// The control under a point of the view around a paragraph.
@MainActor func atomHit(_ view: SceneTextView, _ point: NSPoint) -> NSView? {
  guard !view.isHidden else { return nil }
  let local = view.convert(point, from: view.superview)
  return MacAtomControl.of(view).first { $0.frame.contains(local) }
}

/// Adds the pills of a paragraph to the views that Tab goes through.
@MainActor func appendAtoms(_ view: NSView?, _ stops: inout [NSView]) {
  guard let view = view as? SceneTextView, !view.isHiddenOrHasHiddenAncestor else { return }
  view.layoutSubtreeIfNeeded()
  stops.append(contentsOf: MacAtomControl.of(view))
}
