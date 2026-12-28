import UIKit

final class IndexControl: UIControl {
  struct Entry: Equatable {
    let label: String
    let key: String
  }

  var jump: ((String) -> Void)?
  private var entries: [Entry] = []
  private var selectedIndex = 0

  func setEntries(_ next: [Entry]) {
    guard next != entries else { return }
    let label = entries.isEmpty ? nil : entries[selectedIndex].label
    entries = next
    selectedIndex = next.firstIndex { $0.label == label } ?? 0
    isOpaque = false
    isAccessibilityElement = !next.isEmpty
    accessibilityTraits = .adjustable
    accessibilityLabel = "Section index"
    accessibilityValue = next.isEmpty ? nil : next[selectedIndex].label
    setNeedsDisplay()
  }

  override func tintColorDidChange() {
    super.tintColorDidChange()
    setNeedsDisplay()
  }

  override func draw(_ rect: CGRect) {
    guard !entries.isEmpty else { return }
    let step = bounds.height / CGFloat(entries.count)
    let size = min(13, step * 0.8, bounds.width * 0.8)
    guard size > 0 else { return }
    let font = UIFont.systemFont(ofSize: size, weight: .semibold)
    let attributes: [NSAttributedString.Key: Any] = [
      .font: font, .foregroundColor: tintColor ?? UIColor.systemBlue,
    ]
    for (i, entry) in entries.enumerated() {
      let center = CGPoint(x: bounds.midX, y: bounds.minY + (CGFloat(i) + 0.5) * step)
      if entry.key.isEmpty {
        let icon = UIImage(
          systemName: "magnifyingglass", withConfiguration: UIImage.SymbolConfiguration(font: font))
        icon?.withTintColor(tintColor).draw(
          in: CGRect(x: center.x - size / 2, y: center.y - size / 2, width: size, height: size))
      } else {
        let text = entry.label as NSString
        let box = text.size(withAttributes: attributes)
        text.draw(
          at: CGPoint(x: center.x - box.width / 2, y: center.y - box.height / 2),
          withAttributes: attributes)
      }
    }
  }

  private func choose(_ index: Int) {
    guard entries.indices.contains(index) else { return }
    selectedIndex = index
    accessibilityValue = entries[index].label
    jump?(entries[index].key)
  }

  override func accessibilityIncrement() { choose(selectedIndex + 1) }
  override func accessibilityDecrement() { choose(selectedIndex - 1) }
  override func accessibilityActivate() -> Bool {
    choose(selectedIndex)
    return !entries.isEmpty
  }

  func track(y: CGFloat, began: Bool) -> Bool {
    guard !entries.isEmpty, bounds.height > 0 else { return false }
    let fraction = min(1, max(0, (y - bounds.minY) / bounds.height))
    let index = min(entries.count - 1, Int(fraction * CGFloat(entries.count)))
    if began || index != selectedIndex { choose(index) }
    return true
  }

  override func beginTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
    track(y: touch.location(in: self).y, began: true)
  }

  override func continueTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
    track(y: touch.location(in: self).y, began: false)
  }
}
