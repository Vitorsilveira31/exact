import TipKit
import UIKit

final class TipSlot: UIView {
  var measured: ((CGSize) -> Void)?
  private var tip: TipUIView?

  func show(_ lesson: Lesson, browse: @escaping @MainActor @Sendable () -> Void) {
    guard tip == nil else { return }
    let child = TipUIView(lesson) { action in
      if action.id == "browse" { browse() }
    }
    tip = child
    addSubview(child)
    setNeedsLayout()
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    guard let tip, bounds.width > 0 else { return }
    let size = tip.systemLayoutSizeFitting(
      CGSize(width: bounds.width, height: 0), withHorizontalFittingPriority: .required,
      verticalFittingPriority: .fittingSizeLevel)
    tip.frame = CGRect(origin: .zero, size: size)
    measured?(size)
  }

  func clear() {
    tip?.removeFromSuperview()
    tip = nil
    measured?(.zero)
  }
}
