import UIKit

// A page gets Escape before its navigation controller. A sheet can detach the session view.
extension SceneContent {
  override func accessibilityPerformMagicTap() -> Bool {
    host?.performSystemAction(SceneState.magicTap, from: self) ?? false
  }

  override func accessibilityPerformEscape() -> Bool {
    host?.performSystemAction(SceneState.escapeAction, from: self) ?? false
  }
}
