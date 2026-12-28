import AppKit

final class CaptionLabel: NSView {
  var choices: [[String]] = []
  var report: ((CGSize) -> Void)?
  var reported = CGSize.zero
  private var lines: [String] = []
  var bodyFont: NSFont { .preferredFont(forTextStyle: .body) }
  var lineHeight: CGFloat { NSLayoutManager().defaultLineHeight(for: bodyFont) }
  override var isFlipped: Bool { true }

  override init(frame: NSRect) {
    super.init(frame: frame)
    NSWorkspace.shared.notificationCenter.addObserver(
      self, selector: #selector(textSizeChanged),
      name: NSWorkspace.accessibilityDisplayOptionsDidChangeNotification, object: nil)
  }

  required init?(coder: NSCoder) { nil }

  @objc private func textSizeChanged() {
    fit()
  }

  override func layout() {
    super.layout()
    fit()
  }

  func display(_ lines: [String]) {
    self.lines = lines
    needsDisplay = true
  }

  override func draw(_ dirtyRect: NSRect) {
    bounds.clip()
    let step = lineHeight
    for (i, line) in lines.enumerated() {
      (line as NSString).draw(
        at: CGPoint(x: 0, y: CGFloat(i) * step),
        withAttributes: [.font: bodyFont, .foregroundColor: NSColor.labelColor])
    }
  }
}
