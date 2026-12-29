import UIKit

extension DialogHost {
  struct DialogRect {
    let box: CGRect
    init?(_ pointer: UnsafePointer<Double>?) {
      guard let p = pointer else { return nil }
      box = CGRect(x: p[0], y: p[1], width: p[2], height: p[3])
    }
  }
}

@MainActor final class RectOpener: SheetOpener {
  let local: CGRect
  var isRange: Bool { local.size.width == -.infinity }
  weak var holder: UIView?
  var frame: CGRect?

  func resolve(in host: SessionView) -> UIView? {
    let id = mount.node
    guard let snapshot = host.snapshot, let node = snapshot.node(id),
      node.generation == mount.generation, !snapshot.inert(id)
    else { return nil }
    if let view = host.views[id] {
      frame = nil
      return view.window == nil ? nil : view
    }
    guard host.presentationTier(node, snapshot) != .view,
      let (parent, box) = host.placement(id), parent.window != nil
    else { return nil }
    frame = box
    return parent
  }

  init(_ target: ExactSceneTarget, _ rect: CGRect) {
    local = rect
    super.init(target)
  }

  func visible(_ view: UIView, in window: UIView) -> CGRect? {
    if isRange { return popoverFragment(local, view, window) }
    guard [local.origin.x, local.origin.y, local.width, local.height].allSatisfy(\.isFinite),
      local.size.width > 0, local.size.height > 0
    else { return nil }
    let bounds = frame ?? view.bounds
    let rect = local.offsetBy(dx: bounds.minX, dy: bounds.minY)
    return DialogHost.visibleRect(rect.intersection(bounds), of: view, in: window)?.0
  }
}

@MainActor func rectOpener(_ target: ExactSceneTarget, _ rect: DialogHost.DialogRect) -> SheetOpener
{
  RectOpener(target, rect.box)
}

@MainActor func hasSourceRect(_ controller: UIViewController) -> Bool {
  (controller as? AnchoredPanel)?.opener is RectOpener
}

/// The window stays still while a resize clips the word completely.
@MainActor func pointAtRect(
  _ controller: UIViewController?, _ opener: SheetOpener?, in host: SessionView
) -> Bool {
  guard let opener = opener as? RectOpener else { return true }
  if controller?.viewIfLoaded is DialogHost.Banner {
    NSLog("Exact refused sourceRect on a manual banner. Remove its background to show an arrow.")
    return false
  }
  guard let panel = controller as? AnchoredPanel, let popover = panel.popoverPresentationController,
    let view = opener.resolve(in: host), let window = view.window,
    let shown = opener.visible(view, in: window)
  else {
    if opener.isRange {
      NSLog(
        "Exact refused selectionStart and selectionEnd. Give a visible, nonempty UTF-16 range in a plain text editor."
      )
      return false
    }
    NSLog(
      "Exact refused sourceRect. Give a finite rectangle with positive size visible in the source.")
    return false
  }
  opener.holder = view
  panel.opener = opener
  popover.sourceItem = nil
  popover.sourceView = nil
  popover.sourceRect = shown
  popover.sourceView = window
  placePopover(popover, view, window)
  return true
}

@MainActor func followSourceRect(_ panel: AnchoredPanel, _ dialogs: DialogHost) -> Bool {
  guard let opener = panel.opener as? RectOpener, let host = dialogs.host else { return false }
  let previous = opener.frame
  if let view = opener.resolve(in: host) {
    if opener.isRange && opener.holder !== view {
      dialogs.close(UInt32(panel.view.tag))
      return true
    }
    if opener.isRange || opener.holder !== view || previous != opener.frame,
      let popover = panel.popoverPresentationController, let window = view.window
    {
      opener.holder = view
      panel.follow(popover, view, window)
    }
  } else {
    DispatchQueue.main.async { [weak dialogs, weak panel] in
      guard let panel, panel.opener === opener, opener.resolve(in: host) == nil else { return }
      dialogs?.close(UInt32(panel.view.tag))
    }
  }
  return true
}

@MainActor func attachSourceRect(
  _ popover: UIPopoverPresentationController, _ view: UIView, _ window: UIView
) -> Bool {
  guard let panel = popover.presentedViewController as? AnchoredPanel,
    let opener = panel.opener as? RectOpener
  else { return false }
  if let shown = opener.visible(view, in: window) {
    if shown != popover.sourceRect { popover.sourceRect = shown }
  } else if opener.isRange {
    DispatchQueue.main.async { [weak panel, weak popover] in
      guard let panel, panel.opener === opener, let dialogs = popover?.delegate as? DialogHost,
        opener.visible(view, in: window) == nil
      else { return }
      dialogs.close(UInt32(panel.view.tag))
    }
  }
  return true
}

@MainActor @inline(__always) private func popoverFragment(_: some Any, _: UIView, _: UIView)
  -> CGRect?
{ nil }

@MainActor func retiresAnchor(_ opener: SheetOpener) -> Bool {
  (opener as? RectOpener)?.isRange == true
}
