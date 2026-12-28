import UIKit

@available(iOS 18, *)
extension GlyphTextView {
  override var accessibilityPreviousTextNavigationElement: Any? {
    get { articleNeighbour(host, self, -1) }
    set { super.accessibilityPreviousTextNavigationElement = newValue }
  }
  override var accessibilityNextTextNavigationElement: Any? {
    get { articleNeighbour(host, self, 1) }
    set { super.accessibilityNextTextNavigationElement = newValue }
  }
}
