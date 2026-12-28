import SwiftUI

@MainActor func numericType(_ host: SessionView, _ id: UInt32) -> UIView.Type? {
  (host.textStyle(id)?.numeric ?? 0) >> 6 != 0 || host.views[id] is NumericLabel
    ? NumericLabel.self : nil
}

@MainActor func presentNumber(_ label: UILabel, _ mode: UInt32) {
  (label as? NumericLabel)?.present(mode)
}

final class NumericLabel: TextBoxLabel {
  private(set) var digits: UIHostingController<NumericText>?
  private var mode: UInt32 = 0

  override func drawText(in rect: CGRect) {
    if digits == nil { super.drawText(in: rect) }
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    digits?.view.frame = textContentBounds
  }

  override var textColor: UIColor! {
    didSet { if digits != nil { present(mode) } }
  }

  func present(_ next: UInt32) {
    mode = next
    guard next != 0, let text, !text.isEmpty else {
      digits?.view.removeFromSuperview()
      digits = nil
      setNeedsDisplay()
      return
    }
    let alignment: Alignment =
      textAlignment == .center ? .center : (textAlignment == .right ? .trailing : .leading)
    let content = NumericText(
      text: text, font: Font(font), ink: Color(uiColor: textColor), alignment: alignment,
      countdown: next == 2, previous: digits?.rootView.text,
      reduceMotion: UIAccessibility.isReduceMotionEnabled)
    if let digits {
      digits.rootView = content
    } else {
      let host = UIHostingController(rootView: content)
      host.view.backgroundColor = .clear
      host.view.isUserInteractionEnabled = false
      host.view.accessibilityElementsHidden = true
      host.view.frame = textContentBounds
      addSubview(host.view)
      digits = host
      setNeedsDisplay()
    }
  }
}
