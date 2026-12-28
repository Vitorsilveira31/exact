import UIKit

/// From iOS 26 the page itself is dimmed under a bar, also under a clear one.
@MainActor func dimTop(_ scroll: UIScrollView?, _ dims: Bool) {
  guard #available(iOS 26.0, tvOS 26.0, *) else { return }
  scroll?.topEdgeEffect.isHidden = !dims
}
