import UIKit

/// The scheme of an element, or of the nearest element around it that has one.
@MainActor private func routeStyle(_ host: SessionView, _ node: UInt32) -> UIUserInterfaceStyle {
  guard let scene = host.snapshot else { return .unspecified }
  var next = Int64(node)
  while let id = UInt32(exactly: next) {
    let scope: ExactSceneColourScope? = scene.row(id, .colourscope)
    switch SceneScopeScheme(rawValue: scope?.scheme ?? 0)! {
    case .light: return .light
    case .dark: return .dark
    case .inherit: next = scene.parent(id)
    }
  }
  return .unspecified
}

/// The scheme around a stack. A full screen page takes the session out of the window.
@MainActor private func outerStyle(_ stack: UIView?, _ host: SessionView) -> UIUserInterfaceStyle {
  (stack?.superview ?? host).traitCollection.userInterfaceStyle
}

/// The traits of the bar while it shows this page. The bar can show another page now.
@MainActor func barTraits(_ host: SessionView, _ node: UInt32, _ bar: UINavigationBar)
  -> UITraitCollection
{
  let style = routeStyle(host, node)
  let own = style == .unspecified ? outerStyle(bar.superview, host) : style
  return UITraitCollection(traitsFrom: [
    bar.traitCollection, UITraitCollection(userInterfaceStyle: own),
  ])
}

/// The bar shows a picture of a filled button, drawn in the scheme of that button.
@MainActor func badgeTraits(_ host: SessionView, _ node: UInt32) -> UITraitCollection {
  let style = routeStyle(host, node)
  guard style != .unspecified else { return host.traitCollection }
  return UITraitCollection(traitsFrom: [
    host.traitCollection, UITraitCollection(userInterfaceStyle: style),
  ])
}

// UIKit draws the bars, and the page behind them, outside the view of the route's element.
// The pages of a stack share the bars, so the stack has the scheme of the page on top.
@MainActor @discardableResult private func showRouteStyle(
  _ host: SessionView, _ nav: UINavigationController, _ page: UIViewController
) -> Bool {
  guard let content = page.viewIfLoaded, let stack = nav.viewIfLoaded else { return false }
  let node = UInt32(truncatingIfNeeded: content.tag)
  let style = routeStyle(host, node)
  guard stack.overrideUserInterfaceStyle != style || content.overrideUserInterfaceStyle != style
  else { return false }
  for view in [stack, content] {
    view.overrideUserInterfaceStyle = style
    // The sheet around the page is painted next, in the colours that the page has now.
    if #available(iOS 17, *) { view.updateTraitsIfNeeded() }
  }
  updateStatusBar(host)
  paintFitSheet(host, node)
  return true
}

@MainActor func updateStatusBar(_ host: SessionView) {
  host.window?.rootViewController?.setNeedsStatusBarAppearanceUpdate()
}

/// True when the top page or its stack changed scheme.
@MainActor @discardableResult func refreshBarScheme(_ host: SessionView, _ entry: ExactSceneEntry)
  -> Bool
{
  guard let page = host.controllers[entry.visit], let nav = page.navigationController,
    nav.topViewController === page
  else { return false }
  return showRouteStyle(host, nav, page)
}

// Replacing a page or removing an ancestor can change the scheme without a new scope row.
@MainActor func refreshBarSchemes(_ host: SessionView, _ changed: Set<UInt32>) {
  var repaint = false
  for entry in host.entryByNode.values where refreshBarScheme(host, entry) {
    repaint = true
  }
  if repaint || !changed.isEmpty { refreshChromeBadges(host, nil, nil) }
  #if ROUTED_PAINT
    if repaint {
      host.navigationAncestors.removeAll()
      host.layoutEntries()
    }
  #endif
}

/// A page without a background shows the app's behind its bar. A title in the scheme of the
/// page can be unreadable there. Then the page gets the system's background instead.
@MainActor func hidesTitle(_ host: SessionView, _ content: UIView, _ app: UIView?) -> Bool {
  guard let app else { return false }
  let layer = host.layers[UInt32(app.tag)]
  guard
    let fill = layer?.backgroundColor.map(UIColor.init(cgColor:)) ?? app.backgroundColor
      ?? app.layer.backgroundColor.map(UIColor.init(cgColor:))
  else { return false }
  let style = routeStyle(host, UInt32(truncatingIfNeeded: content.tag))
  guard style != .unspecified else { return false }
  // The contrast of a white or a black title is under 3:1.
  let under = barLuminance(fill, app.traitCollection)
  return style == .dark ? under > 0.3 : under < 0.1
}

@MainActor func followShownPage(
  _ host: SessionView, _ nav: UINavigationController, _ page: UIViewController
) {
  showRouteStyle(host, nav, page)
  guard let change = nav.transitionCoordinator, let from = change.viewController(forKey: .from),
    from !== page, let old = from.viewIfLoaded
  else { return }
  // A page without a scheme would take the next page's while it slides away.
  let held =
    old.overrideUserInterfaceStyle == .unspecified
    && nav.view.overrideUserInterfaceStyle != .unspecified
  if held { old.overrideUserInterfaceStyle = outerStyle(nav.view, host) }
  change.animate(alongsideTransition: nil) { [weak host, weak nav, weak from, weak old] change in
    if held { old?.overrideUserInterfaceStyle = .unspecified }
    if change.isCancelled, let host, let nav, let from { showRouteStyle(host, nav, from) }
  }
}

extension ScreenController {
  // UIKit gives the status bar the scheme of the bar below it. When the pages start below
  // the status bar, the background of the window is behind it.
  override var preferredStatusBarStyle: UIStatusBarStyle {
    let inherited = super.preferredStatusBarStyle
    if #available(iOS 27, *) { return inherited }
    guard inherited == .default, let host = soleSession, host.frame.minY > 0,
      let screen = viewIfLoaded,
      let ground = screen.backgroundColor,
      host.controllers.values.contains(where: {
        guard let stack = $0.navigationController?.viewIfLoaded else { return false }
        return stack.overrideUserInterfaceStyle != .unspecified && stack.isDescendant(of: host)
      })
    else { return inherited }
    let under = barLuminance(ground, screen.traitCollection)
    return under > 0.18 ? .darkContent : .lightContent
  }
}

@MainActor private func paintFitSheet(_: some UIView, _: UInt32) {}
@MainActor private func refreshChromeBadges<T: UIView>(
  _: T, _: Set<UInt32>?, _: Set<UInt32>?
) {}
