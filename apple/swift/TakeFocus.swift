import UIKit

@inline(__always) private func admitsFocus<T: UIView>(_ view: T) -> Bool {
  !view.isHidden && view.isUserInteractionEnabled
}

extension SessionView {
  /// Focus a field, canvas or box that is shown and enabled in the key window.
  func takeFocus(_ id: UInt32, _ view: UIView) -> Bool {
    guard let window, window.isKeyWindow, !window.isHidden, let snapshot,
      let node = snapshot.node(id), node.flags & SceneFlag.disabled == 0,
      view.tag == Int(id), view.window === window, view.canBecomeFirstResponder
    else { return false }
    // UIKit can omit a wrapper or move a header field outside its authored ancestors.
    var current: UInt32? = id
    while let key = current {
      if snapshot.displayNone(key) { return false }
      current = UInt32(exactly: snapshot.parent(key))
    }
    let hierarchy = sequence(first: view, next: \.superview)
    return hierarchy.allSatisfy { admitsFocus($0) }
      && (view.isFirstResponder || view.becomeFirstResponder())
  }
}
