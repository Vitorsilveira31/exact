import UIKit

extension NavigationChecks {
  func headingInset(_ host: SessionView) {
    guard let window = host.window, let nav = host.navigation.values.first,
      let scroll = nav.topViewController?.contentScrollView(for: .top),
      let marker = button("Change padding"),
      let label = host.views.values.compactMap({ $0 as? UILabel }).first(where: {
        $0.text == "Peaks"
      }),
      let header = label.superview, header.isDescendant(of: scroll)
    else {
      check(false, "heading, marker or scroll missing")
      finish()
      return
    }
    if stage == 0 {
      insetScroll = scroll
      scroll.contentOffset.y = 200
    }
    let y = header.convert(header.bounds, to: window).minY
    let edge = nav.navigationBar.convert(nav.navigationBar.bounds, to: window).maxY
    geometry.append([
      "width": window.bounds.width, "window": window.safeAreaInsets.top,
      "rev": host.snapshot?.header.revision ?? 0,
      "safe": scroll.safeAreaInsets.top,
      "inset": scroll.adjustedContentInset.top, "offset": scroll.contentOffset.y,
      "top": y, "bar": edge, "marker": marker.convert(marker.bounds, to: window).minY,
    ])
    check(
      scroll === insetScroll && scroll.contentInsetAdjustmentBehavior == .automatic
        && scroll.automaticallyAdjustsScrollIndicatorInsets,
      "scroll identity or policy")
    check(edge > 0 && abs(y - edge) <= 0.5, "heading at \(y), bar ends at \(edge)")
    checkHeadingMotion(nav, header, marker, scroll, window, edge) {
      if self.stage == 9 { return self.finish() }
      marker.sendActions(for: .touchUpInside)
      self.stage += 1
      DispatchQueue.main.asyncAfter(deadline: .now() + 0.25) { self.next() }
    }
  }

  // The bar shows the button. UIKit would still draw the icon of a button without a size.
  func coveredHeader(_ host: SessionView) {
    func close() -> UIView? {
      guard let scene = host.snapshot else { return nil }
      return host.views.first { scene.name($0.key) == "Close" && $0.value is UIControl }?.value
    }
    func drawn() -> Bool {
      var at = close()
      guard at?.window != nil else { return false }
      while let view = at, !view.isHidden { at = view.superview }
      return at == nil
    }
    func settled(_ inPage: Bool) async -> Bool {
      await waitUntil {
        let bar =
          (host.window?.rootViewController?.presentedViewController)
          as? UINavigationController
        return host.acknowledgement == nil && close()?.window != nil
          && bar?.isBeingPresented == false
          && bar?.transitionCoordinator == nil && bar?.isNavigationBarHidden == inPage
      }
    }
    Task { @MainActor in
      defer { finish() }
      press("Open settings")
      for inPage in [false, true, false] {
        check(await settled(inPage), "the sheet did not settle")
        check(drawn() == inPage, "the page \(inPage ? "hides" : "draws") the button")
        if inPage {
          check((close()?.bounds.width ?? 0) >= 20, "the button has no size in the page")
        }
        stage += 1
        if stage < 3 { press("Toggle bar") }
      }
    }
  }
}
