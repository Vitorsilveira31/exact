import UIKit

// A scroller with an interactive dismissal mode moves the docked keyboard with the finger.
// UIKit places the keyboard guide before it calls this target, and when the finger lifts it
// reports the frame, duration and curve of the rest of the way to KeyboardHost.
@MainActor func followKeyboardDrag(_ scroll: UIScrollView) {
  let (pan, action) = (scroll.panGestureRecognizer, #selector(KeyboardHost.dragged(_:)))
  pan.removeTarget(KeyboardHost.self, action: action)
  let modes: [UIScrollView.KeyboardDismissMode] = [.interactive, .interactiveWithAccessory]
  if modes.contains(scroll.keyboardDismissMode) {
    pan.addTarget(KeyboardHost.self, action: action)
  }
}

extension KeyboardHost {
  @objc fileprivate static func dragged(_ pan: UIPanGestureRecognizer) {
    guard pan.state == .changed, let scroll = pan.view as? UIScrollView,
      let screen = scroll.window?.rootViewController as? ScreenController
    else { return }
    attached(to: screen)?.followFinger(on: scroll)
  }

  private func followFinger(on scroll: UIScrollView) {
    guard let controller, let root = controller.viewIfLoaded, let reported = observedFrame
    else { return }
    let previous = heldFrame
    heldFrame = nil
    let rest = resolve(reported, in: root)
    let guide = root.keyboardLayoutGuide.layoutFrame
    let docked = rest.frame.intersection(root.bounds)
    let sliding = rest.docked ? slidingSheet(of: scroll) : nil
    if let sliding {
      if let transition = sliding.transitionCoordinator, sheetTransition !== transition {
        followReturn(sliding, transition)
      }
      draggedList = scroll
      fitPage(controller)
    }
    // An undocking keyboard narrows its guide before UIKit reports a frame.
    if rest.docked, guide.minY > docked.minY, abs(guide.minX - docked.minX) <= 1,
      abs(guide.maxX - docked.maxX) <= 1, sliding == nil
    {
      heldFrame = CGRect(
        x: guide.minX, y: guide.minY, width: guide.width, height: root.bounds.maxY - guide.minY)
    }
    guard heldFrame != previous else { return }
    draggedList = scroll
    let minY = openKeyboardMinY(in: root)
    if minY != laidOutMinY {
      prepareResize(to: minY)
      root.setNeedsLayout()
      fitPage(controller)
    }
    keyboardGuideMoved(controller)
  }

  // When the drag is cancelled UIKit puts the model frame back at once.
  // Follow the sheet on screen until the transition hands it back.
  private func followReturn(
    _ sheet: UIViewController, _ transition: UIViewControllerTransitionCoordinator
  ) {
    sheetTransition = transition
    let target = SheetReturn { [weak self, weak sheet, weak transition] in
      guard let self, let controller, let transition, self.sheetTransition === transition,
        sheet?.viewIfLoaded?.window != nil, sheet?.transitionCoordinator === transition
      else { return false }
      self.fitPage(controller)
      return true
    }
    let link = CADisplayLink(target: target, selector: #selector(SheetReturn.tick))
    transition.notifyWhenInteractionChanges { context in
      if context.isCancelled { link.add(to: .main, forMode: .common) }
    }
    transition.animate(alongsideTransition: nil) { [weak self, weak transition] context in
      link.invalidate()
      guard let self, let transition, self.sheetTransition === transition else { return }
      self.sheetTransition = nil
      self.draggedList = nil
      if context.isCancelled, let controller = self.controller { self.fitPage(controller) }
    }
  }

  @MainActor private final class SheetReturn {
    let update: () -> Bool

    init(_ update: @escaping () -> Bool) { self.update = update }

    @objc func tick(_ link: CADisplayLink) {
      if !update() { link.invalidate() }
    }
  }

  // A sheet sliding as a whole can cover more of its page even when the keyboard
  // guide stands still. UIKit changes the height instead when moving between detents.
  private func slidingSheet(of scroll: UIScrollView) -> UIViewController? {
    let owner = sequence(first: scroll as UIResponder, next: \.next).lazy
      .compactMap { $0 as? UIViewController }.first
    guard let presented = owner?.presentingViewController?.presentedViewController,
      let sheet = presented.presentationController, let page = sheet.presentedView
    else { return nil }
    let rest = sheet.frameOfPresentedViewInContainerView
    guard page.frame.minY > rest.minY + 1, page.frame.height >= rest.height - 1 else { return nil }
    return presented
  }
}

@MainActor func returningSheetTop(_ content: UIView, _ host: UIView, _ keys: CGRect) -> CGFloat? {
  guard let owner = content.next as? UIViewController,
    owner.transitionCoordinator?.isCancelled == true,
    let shown = content.layer.presentation(), let root = host.layer.presentation()
  else { return nil }
  return shown.convert(keys, from: root).minY
}
