import UIKit

/// UIKit shrinks the title to the width that the symbol and the insets leave it
/// (https://developer.apple.com/documentation/uikit/uilabel/adjustsfontsizetofitwidth).
@MainActor func shrinkButtonTitle(_ view: SessionView, _ button: UIButton, _ id: UInt32) {
  let row: ExactSceneButtonFace? = view.snapshot?.row(id, .buttonface)
  let scale = CGFloat(row?.title_scale ?? 0)
  guard let label = button.titleLabel, label.minimumScaleFactor != scale else { return }
  label.adjustsFontSizeToFitWidth = scale > 0
  label.minimumScaleFactor = scale
  // Neither property draws the label again, so it would keep the size it had.
  label.setNeedsDisplay()
}
