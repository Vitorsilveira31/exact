import AppKit

final class ReviewButton: NSButton {
  weak var owner: ReviewUndo? {
    didSet {
      target = owner
      action = owner == nil ? nil : #selector(ReviewUndo.press)
    }
  }

  func labelAction(_ name: String) { title = "Undo " + name }

  override func viewDidMoveToWindow() {
    super.viewDidMoveToWindow()
    owner?.attach()
  }
}
