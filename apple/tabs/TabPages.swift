import UIKit

@MainActor func tabSlot(_ host: TabBarHost, _ page: UIViewController?) -> UIViewController? {
  guard let child = page?.children.first, host.slotControllers.contains(child) else { return page }
  return child
}

// UIKit owns a distinct controller for each root. Move the retained slot
// when a sidebar link or compact tab presents it under a different root.
@MainActor func sidebarPage(_ view: SessionView, _ slot: UIViewController) -> UIViewController {
  let page = makeTabSlot(view)
  mountSlot(slot, in: page)
  return page
}

@available(iOS 18.0, *)
@MainActor func restoreSidebarSlot(_ host: TabBarHost, _ tab: UITab, _ slot: UIViewController) {
  guard let page = tab.viewController, slot.parent !== page else { return }
  mountSlot(slot, in: page)
  // A press on the current route can leave the revision unchanged.
  DispatchQueue.main.async { [weak host] in
    guard let host, let session = host.sessionView else { return }
    host.sync(on: session)
  }
}

@MainActor private func mountSlot(_ slot: UIViewController, in page: UIViewController) {
  guard slot.parent !== page else { return }
  for child in page.children + [slot] where child.parent != nil {
    child.willMove(toParent: nil)
    child.view.removeFromSuperview()
    child.removeFromParent()
  }
  page.addChild(slot)
  slot.view.frame = page.view.bounds
  slot.view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
  page.view.addSubview(slot.view)
  slot.didMove(toParent: page)
}

@available(iOS 18.0, *)
@MainActor func showTabPage(_ host: TabBarHost, _ chosen: UITab, _ index: Int) {
  if let page = (chosen.parent ?? chosen).viewController {
    mountSlot(host.slotControllers[index], in: page)
  }
}
