import UIKit

final class CaptionLabel: UILabel {
  var choices: [[String]] = []
  var report: ((CGSize) -> Void)?
  var reported = CGSize.zero
  var bodyFont: UIFont { .preferredFont(forTextStyle: .body, compatibleWith: traitCollection) }
  var lineHeight: CGFloat { ceil(bodyFont.lineHeight) }

  override func traitCollectionDidChange(_ previousTraitCollection: UITraitCollection?) {
    super.traitCollectionDidChange(previousTraitCollection)
    if previousTraitCollection?.preferredContentSizeCategory
      != traitCollection.preferredContentSizeCategory
    {
      fit()
      setNeedsDisplay()
    }
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    fit()
  }

  func display(_ lines: [String]) {
    clipsToBounds = true
    font = bodyFont
    isAccessibilityElement = false
    let next = lines.joined(separator: "\n")
    if text != next { text = next }
  }

  // UILabel clips a multiline string at its first newline in clipping mode.
  override func drawText(in rect: CGRect) {
    guard let text else { return }
    for (i, line) in text.components(separatedBy: "\n").enumerated() {
      (line as NSString).draw(
        at: CGPoint(x: rect.minX, y: rect.minY + CGFloat(i) * lineHeight),
        withAttributes: [.font: bodyFont, .foregroundColor: UIColor.label])
    }
  }
}
