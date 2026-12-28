import UIKit

// A retained frame moves with the layout that UIKit animates.
@MainActor func joinLayout(_ host: SessionView, _ change: () -> Void) {
  guard host.joinsLayout else { return change() }
  let enabled = UIView.areAnimationsEnabled
  UIView.setAnimationsEnabled(true)
  defer { UIView.setAnimationsEnabled(enabled) }
  change()
}

// A layer without a view has no action of its own. Run the one that UIKit gives a view.
@MainActor func joinLayout(
  _ host: SessionView, _ layer: CALayer, _ keys: [String], _ change: () -> Void
) {
  guard host.joinsLayout, layer.superlayer != nil else { return change() }
  joinLayout(host) {
    let actions = keys.map { ($0, host.action(for: layer, forKey: $0)) }
    change()
    for (key, action) in actions { action?.run(forKey: key, object: layer, arguments: nil) }
  }
}
