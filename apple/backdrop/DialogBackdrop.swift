import UIKit

private final class DialogBackdropView: UIVisualEffectView {
  var blur = false

  override func didMoveToWindow() {
    super.didMoveToWindow()
    let change = UIAccessibility.reduceTransparencyStatusDidChangeNotification
    NotificationCenter.default.removeObserver(self, name: change, object: nil)
    guard window != nil else { return }
    NotificationCenter.default.addObserver(
      self, selector: #selector(refreshMaterial), name: change, object: nil)
    refreshMaterial()
  }

  @objc func refreshMaterial() {
    let enabled = blur && !UIAccessibility.isReduceTransparencyEnabled
    if enabled != (effect != nil) {
      effect = enabled ? UIBlurEffect(style: .systemUltraThinMaterial) : nil
    }
  }
}

@MainActor func paintDialogBackdrop(
  _ panel: DialogHost.ContentController, _ row: ExactSceneDialog, _ host: SessionView
) {
  guard row.kind == 1, let snapshot = host.snapshot,
    let content = panel.viewIfLoaded as? SceneContent
  else { return }
  // A scene reorder can mount the card at index zero.
  let children = content.subviews
  let held = children.first { $0 is DialogBackdropView } as? DialogBackdropView
  let dim = UIColor.black.withAlphaComponent(0.2)
  guard row.backdrop_flags != 0 else {
    if let held {
      held.removeFromSuperview()
      content.overrideUserInterfaceStyle = .unspecified
      content.backgroundColor = dim
    }
    return
  }
  let view = held ?? DialogBackdropView(effect: nil)
  if held == nil {
    panel.modalTransitionStyle = .crossDissolve
    content.backgroundColor = .clear
    view.frame = content.bounds
    view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
    view.isUserInteractionEnabled = false
    view.accessibilityElementsHidden = true
  }
  if children.first !== view { content.insertSubview(view, at: 0) }

  // UIKit presents the panel outside the views that carry its scheme.
  let style = dialogStyle(snapshot, row.node)
  if content.overrideUserInterfaceStyle != style { content.overrideUserInterfaceStyle = style }
  view.blur = row.backdrop_flags & 2 != 0
  view.refreshMaterial()
  view.contentView.backgroundColor =
    row.backdrop_flags & 1 == 0
    ? dim : host.dynamicColor(row.backdrop_light, row.backdrop_dark)
}
