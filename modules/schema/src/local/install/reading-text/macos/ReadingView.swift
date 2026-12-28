import AppKit

final class ReadingTextView: NSTextView {
  weak var sentence: Sentence?
  private var selectedDuringClick = false
  private weak var pending: Timer?

  override func setSelectedRanges(
    _ ranges: [NSValue], affinity: NSSelectionAffinity, stillSelecting: Bool
  ) {
    if stillSelecting && ranges.contains(where: { $0.rangeValue.length > 0 }) {
      selectedDuringClick = true
    }
    super.setSelectedRanges(ranges, affinity: affinity, stillSelecting: stillSelecting)
  }

  func cancelClick() { pending?.invalidate() }

  override func mouseDown(with event: NSEvent) {
    if event.clickCount > 1 { cancelClick() } else { pending?.fire() }
    selectedDuringClick = selectedRange().length > 0
    let point = convert(event.locationInWindow, from: nil)
    super.mouseDown(with: event)
    guard event.clickCount == 1, !selectedDuringClick, selectedRange().length == 0,
      event.modifierFlags.intersection([.shift, .command, .option, .control]).isEmpty,
      let id = sentence?.span(at: point)
    else { return }
    // AppKit sends the first click before it knows whether the reader is selecting a word.
    pending = Timer.scheduledTimer(withTimeInterval: NSEvent.doubleClickInterval, repeats: false) {
      [weak self] _ in
      MainActor.assumeIsolated {
        guard let self, self.window != nil else { return }
        try? self.sentence?.emitActivated(id)
      }
    }
  }
}

final class ReadingView: NSView {
  let text = ReadingTextView(usingTextLayoutManager: true)
  private weak var sentence: Sentence?
  override var isFlipped: Bool { true }
  var storage: NSTextStorage { text.textStorage! }
  var bodyFont: NSFont { .preferredFont(forTextStyle: .body) }
  var ink: NSColor { .labelColor }
  var origin: CGPoint { text.textContainerOrigin }

  func prepare(_ sentence: Sentence) {
    self.sentence = sentence
    text.drawsBackground = false
    text.isEditable = false
    text.isSelectable = true
    text.isRichText = false
    text.isVerticallyResizable = false
    let container = text.textContainer!
    container.lineFragmentPadding = 0
    container.widthTracksTextView = true
    container.heightTracksTextView = false
    container.size.height = .greatestFiniteMagnitude
    addSubview(text)
    text.sentence = sentence
  }

  var measuredHeight: CGFloat {
    let manager = text.textLayoutManager!
    manager.ensureLayout(for: manager.documentRange)
    return manager.usageBoundsForTextContainer.maxY + origin.y
  }

  func clearSelection() {
    text.cancelClick()
    text.setSelectedRange(NSRange(0..<0))
  }

  func inset(_ room: CGFloat) {
    text.textContainerInset = CGSize(width: 0, height: room)
  }

  func describe(_ hint: String?) { text.setAccessibilityHelp(hint) }

  func refresh() {
    needsLayout = true
    needsDisplay = true
  }

  override func viewDidChangeEffectiveAppearance() {
    super.viewDidChangeEffectiveAppearance()
    refresh()
  }

  override func layout() {
    super.layout()
    text.frame = bounds
    sentence?.layout()
  }

  override func draw(_ rect: CGRect) {
    if let context = NSGraphicsContext.current?.cgContext {
      sentence?.draw(context, accent: .controlAccentColor)
    }
  }
}
