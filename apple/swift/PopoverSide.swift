import UIKit

@MainActor func dialogController(_ dialog: ExactSceneDialog) -> DialogHost.ContentController {
  dialog.kind == 3 ? anchoredPanel(dialog) : DialogHost.ContentController()
}

@MainActor func updatePopover(
  _ controller: UIViewController, _ row: ExactSceneDialog, in dialogs: DialogHost
) {
  guard let panel = controller as? AnchoredPanel, !panel.isBeingDismissed else { return }
  if row.has_detents != 0 {
    // The sheet uses detents. Its regular-width popover needs the content size to test the fit.
    let size = row.side == 0 ? .zero : dialogs.host?.snapshot?.node(row.node)?.frame.size ?? .zero
    if panel.preferredContentSize != size { panel.preferredContentSize = size }
  }
  panel.side = row.side
  guard dialogs.stands(row.node) else { return }
  if !followSourceRect(panel, dialogs) { followNamedBox(panel) }
}

@MainActor func stopFollowingAnchor(_ controller: UIViewController) {
  guard let panel = controller as? AnchoredPanel else { return }
  panel.stop()
  panel.opener = nil
}

@MainActor func placePopover(
  _ popover: UIPopoverPresentationController, _ anchor: UIView, _ container: UIView
) {
  popover.permittedArrowDirections = .any
  (popover.presentedViewController as? AnchoredPanel)?.follow(popover, anchor, container)
}

class AnchoredPanel: DialogHost.ContentController {
  var side: UInt32 = 0 {
    didSet {
      if side != oldValue { place?(preferredContentSize) }
    }
  }
  private(set) var observations: [NSKeyValueObservation] = []
  private var place: ((CGSize) -> Void)?

  override var preferredContentSize: CGSize {
    willSet { place?(newValue) }
  }

  override func viewDidDisappear(_ animated: Bool) {
    super.viewDidDisappear(animated)
    if isBeingDismissed || presentingViewController == nil { stop() }
  }

  func reposition() { place?(preferredContentSize) }

  func stop() {
    watchPopoverEdits(self, nil)
    observations.removeAll()
    place = nil
  }

  func follow(
    _ popover: UIPopoverPresentationController, _ anchor: UIView, _ container: UIView
  ) {
    stop()
    place = { [weak self, weak popover, weak container, weak anchor] size in
      guard let side = self?.side, let popover, let container, let anchor else { return }
      let shown = popover.sourceRect
      if popover.sourceItem == nil && popover.containerView != nil {
        _ = DialogHost.attachPopover(popover, to: anchor, in: container)
      }
      let rect =
        popover.sourceItem == nil
        ? popover.sourceRect : anchor.convert(anchor.bounds, to: container)
      let safe = container.bounds.inset(by: container.safeAreaInsets)
      let arrows = Self.direction(side, rect, safe, size)
      let turned = popover.permittedArrowDirections != arrows
      if turned { popover.permittedArrowDirections = arrows }
      guard popover.containerView != nil else { return }
      // UIKit caches the arrow while the source stays attached.
      if popover.sourceItem == nil {
        guard turned || popover.sourceRect != shown else { return }
        popover.sourceView = nil
        popover.sourceView = container
      } else if turned {
        popover.sourceItem = nil
        popover.sourceItem = anchor
      }
    }
    let origin = watchPopoverEdits(self, anchor) ?? anchor
    reposition()
    let moved = { [weak self] in self?.reposition() }
    observations.append(container.observe(\.safeAreaInsets) { _, _ in moved() })
    for view in sequence(first: origin, next: \.superview) {
      observations.append(view.layer.observe(\.bounds) { _, _ in moved() })
      if view === container { break }
      observations.append(view.layer.observe(\.position) { _, _ in moved() })
    }
  }

  // UIKit can shrink a popover to fit the only permitted arrow. Reserve 10 points
  // at the safe edge and 13 for the arrow before committing to either side.
  private static func direction(
    _ side: UInt32, _ rect: CGRect, _ safe: CGRect, _ size: CGSize
  ) -> UIPopoverArrowDirection {
    guard side != 0, size.width > 0, size.height > 0 else { return .any }
    let vertical = side <= 2
    let before = vertical ? rect.minY - safe.minY : rect.minX - safe.minX
    let after = vertical ? safe.maxY - rect.maxY : safe.maxX - rect.maxX
    let needed = (vertical ? size.height : size.width) + 23
    let first: UIPopoverArrowDirection = vertical ? .down : .right
    let last: UIPopoverArrowDirection = vertical ? .up : .left
    if before < needed { return after >= needed ? last : .any }
    if after < needed { return first }
    return side == 1 || side == 3 ? first : last
  }
}

@MainActor @inline(__always) private func anchoredPanel(_: some Any) -> AnchoredPanel {
  AnchoredPanel()
}
@MainActor @inline(__always) private func followSourceRect(_: some AnchoredPanel, _: DialogHost)
  -> Bool
{ false }
@MainActor @inline(__always) private func followNamedBox(_: some AnchoredPanel) {}

@MainActor @discardableResult @inline(__always) private func watchPopoverEdits(
  _: some AnyObject, _: UIView?
) -> UIView? { nil }
