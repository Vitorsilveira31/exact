import UIKit

// A sheet's banner is beside the sheet in UIKit's presentation container.
extension DialogHost.Banner {
  fileprivate var actionSheet: SceneContent? {
    guard let sheet = window?.actionContainer as? SceneContent,
      sheet.host?.dialogues.bannerOwner(self, starting: true)?.viewIfLoaded === sheet
    else { return nil }
    return sheet
  }

  override func accessibilityPerformMagicTap() -> Bool {
    actionSheet?.accessibilityPerformMagicTap() ?? false
  }

  override func accessibilityPerformEscape() -> Bool {
    actionSheet?.accessibilityPerformEscape() ?? false
  }
}

extension UIControl {
  fileprivate func inActionBanner(over container: UIView) -> Bool {
    for case let banner as DialogHost.Banner in sequence(first: self as UIView, next: \.superview) {
      return banner.actionSheet === container
    }
    return false
  }
}
