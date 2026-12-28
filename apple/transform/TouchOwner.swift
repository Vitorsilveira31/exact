import UIKit

extension LayoutPan {
  @objc(gestureRecognizer:shouldReceiveTouch:)
  func gestureRecognizer(_ recognizer: UIGestureRecognizer, shouldReceive touch: UITouch) -> Bool {
    guard let root = recognizer.view, let hit = touch.view, hit.isDescendant(of: root) else {
      return true
    }
    var view: UIView? = hit
    while let child = view, child !== root {
      if let box = child as? SceneNativeViewContainer,
        let owner = box.instance as? ExactTouchOwner, owner.claims(touch)
      {
        return false
      }
      view = child.superview
    }
    return true
  }
}
