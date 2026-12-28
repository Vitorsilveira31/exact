import UIKit

/// The clock and the battery take the colour that can be read over the page.
class ClockScreen: LaunchScreen {
  var clock = UIStatusBarStyle.default {
    didSet { if clock != oldValue { setNeedsStatusBarAppearanceUpdate() } }
  }
  override var preferredStatusBarStyle: UIStatusBarStyle { clock }
}
