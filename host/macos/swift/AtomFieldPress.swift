import AppKit

/// A field whose pills hear a press. A press leaves the focus and the selection where they are.
extension MacMarkdownArea {
  private static let pressToken = NSObject()

  fileprivate var presses: [FieldPress] {
    get {
      let owner = UnsafeRawPointer(Unmanaged.passUnretained(Self.pressToken).toOpaque())
      return objc_getAssociatedObject(self, owner) as? [FieldPress] ?? []
    }
    set {
      let owner = UnsafeRawPointer(Unmanaged.passUnretained(Self.pressToken).toOpaque())
      objc_setAssociatedObject(self, owner, newValue, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
      needsLayout = true
    }
  }

  override func layout() {
    super.layout()
    let presses = hasMarkedText() ? [] : presses
    if let last = presses.last, let layout = textLayoutManager,
      let start = layout.textContentManager?.documentRange.location,
      let end = layout.textContentManager?.location(start, offsetBy: last.press.end),
      let span = NSTextRange(location: start, end: end)
    {
      // The place of text that has not been laid out is a guess.
      layout.ensureLayout(for: span)
    }
    let pills = presses.enumerated().compactMap { order, pill -> PressedPill? in
      guard let frame = frame(ofPillAt: pill.press.start), !frame.isEmpty else { return nil }
      return PressedPill(
        host: host, press: pill.press, source: pill.source, name: pill.name, order: order,
        frame: frame)
    }
    MacAtomControl.lay(pills, over: self, focus: false)
  }

  override func setMarkedText(_ string: Any, selectedRange: NSRange, replacementRange: NSRange) {
    super.setMarkedText(string, selectedRange: selectedRange, replacementRange: replacementRange)
    needsLayout = true
  }

  override func accessibilityChildren() -> [Any]? {
    let children = super.accessibilityChildren() ?? []
    let pills = MacAtomControl.of(self).compactMap(NSAccessibility.unignoredDescendant(of:))
    return children
      + pills.filter { pill in
        !children.contains { $0 as AnyObject === pill as AnyObject }
      }
  }
}

@MainActor func readPresses(_ area: MacMarkdownArea, _ atoms: FieldAtoms, _ text: NSTextStorage) {
  area.presses = atoms.presses(area.nodeId, text, plain: area.formatting == nil)
}
