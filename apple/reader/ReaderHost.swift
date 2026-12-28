import UIKit
import WebKit

@MainActor func isReader(_ view: UIView) -> Bool { view is ExactWebViewReader }

/// A page that leaves the screen shows its document until it is gone.
@MainActor func retireReader(_ host: SessionView, _ view: UIView, keepingDisplay: Bool) {
  if !keepingDisplay { (view as? ExactWebViewReader)?.detach() }
}

@MainActor func resetRecycledReader(_ host: SessionView, _ view: UIView) {
  (view as? ExactWebViewReader)?.detach()
}

@MainActor func closeReaders(_ host: SessionView) {
  for case let reader as ExactWebViewReader in host.views.values { reader.detach() }
}
