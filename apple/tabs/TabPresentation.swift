import UIKit

@MainActor func reportTabPresentation(_ host: SessionView) {
  host.scheduleViewportUpdate()
}

@MainActor func tabPresentation(_ host: SessionView, _ node: UInt32) -> UInt16 {
  guard #available(iOS 18, *),
    let view = host.views[node] ?? geometryPage(host, node) ?? host.placement(node)?.0,
    let window = view.window
  else { return 0 }
  var next: UIResponder? = view
  while let responder = next {
    next = responder.next
    guard let tabs = responder as? UITabBarController else { continue }
    guard let root = tabs.viewIfLoaded, root.window === window,
      let page = tabs.selectedViewController?.viewIfLoaded, view.isDescendant(of: page)
    else { return 0 }
    if tabs.sidebar.delegate == nil { tabs.sidebar.delegate = host }
    if root.traitCollection.userInterfaceIdiom == .pad, tabs.mode != .tabBar,
      !tabs.sidebar.isHidden
    {
      let groups = tabs.tabs.contains { $0 is UITabGroup && !$0.isHidden }
      return groups ? 0xd0 : 0x50
    }
    guard !tabs.isTabBarHidden else { return 0 }
    let bar = tabs.tabBar
    // On iPad the top bar can be visible while the bottom UITabBar is detached.
    if bar.window == nil, root.traitCollection.userInterfaceIdiom == .pad {
      let top: CGFloat
      if #available(iOS 26, *) {
        top = tabs.contentLayoutGuide.layoutFrame.minY
      } else {
        top = page.convert(page.safeAreaLayoutGuide.layoutFrame, to: root).minY
      }
      return top > root.safeAreaLayoutGuide.layoutFrame.minY ? 0x10 : 0
    }
    guard bar.window === window, !bar.isHidden, bar.alpha > 0 else {
      return 0
    }
    let frame = bar.convert(bar.bounds, to: root).intersection(root.bounds)
    guard !frame.isEmpty else { return 0 }
    let content: CGRect
    if #available(iOS 26, *) {
      content = tabs.contentLayoutGuide.layoutFrame
    } else {
      content = page.convert(page.bounds, to: root)
    }
    if frame.height > frame.width {
      let left = frame.midX < content.midX
      return left == (root.effectiveUserInterfaceLayoutDirection == .leftToRight) ? 0x30 : 0x40
    }
    return frame.midY < content.midY ? 0x10 : 0x20
  }
  return 0
}
