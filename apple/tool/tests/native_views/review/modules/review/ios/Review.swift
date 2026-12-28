import UIKit

final class ReviewButton: UIButton {
  weak var owner: ReviewUndo? {
    didSet {
      removeTarget(oldValue, action: #selector(ReviewUndo.press), for: .touchUpInside)
      if let owner { addTarget(owner, action: #selector(ReviewUndo.press), for: .touchUpInside) }
    }
  }

  func labelAction(_ name: String) {
    configuration = .plain()
    setTitle("Undo " + name, for: .normal)
  }

  override func didMoveToWindow() {
    super.didMoveToWindow()
    owner?.attach()
  }
}
