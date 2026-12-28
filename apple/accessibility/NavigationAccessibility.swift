import UIKit

extension SessionView {
  @inline(__always)
  func navigationAccessibility(_ content: () -> [Any]) -> [Any]? {
    // A sheet can leave its presenter interactive. Use the mounted visit's
    // published state, including any blocking sheet below an undimmed one.
    var separate = [UIView]()
    for (group, nav) in modals.navigation where !nav.isBeingDismissed {
      guard nav.presentingViewController?.presentedViewController === nav else { continue }
      guard let root = nav.viewControllers.first, let sheet = nav.viewIfLoaded,
        let tag = root.viewIfLoaded?.tag, let node = UInt32(exactly: tag),
        let entry = entryByNode[node], entry.modal_group == group,
        controllers[entry.visit] === root, entry.presenterLive
      else { return nil }
      separate.append(sheet)
    }
    // UIKit asks each sheet for its own controls and viewless elements.
    func page() -> [Any] {
      if separate.isEmpty { return content() }
      return content().filter { element in
        let container = (element as? UIAccessibilityElement)?.accessibilityContainer
        guard let view = element as? UIView ?? container as? UIView else { return true }
        return !separate.contains { view.isDescendant(of: $0) }
      }
    }
    if !navigation.isEmpty, let snapshot {
      let controllers =
        mountOrder(snapshot.all).compactMap { navigation[$0] } + splitColumnNavs()
      // UIKit can place controls next to the page, including on the
      // enclosing split. The session publishes the page itself.
      var bars: [Any] = []
      var visitedSplitParents = Set<ObjectIdentifier>()
      func visible(_ view: UIView) -> Bool {
        !view.isHidden && !view.accessibilityElementsHidden && view.alpha > 0.01
      }
      func mounted(_ view: UIView) -> Bool {
        sequence(first: view, next: \.superview).first { $0 === self || !visible($0) } === self
      }
      for controller in controllers {
        guard let root = controller.viewIfLoaded, mounted(root) else { continue }
        guard let page = controller.topViewController?.viewIfLoaded,
          page.isDescendant(of: root)
        else {
          if visible(controller.navigationBar) { bars.append(controller.navigationBar) }
          continue
        }
        let editor = floatingSearchEditor(controller)
        for child in root.subviews where visible(child) {
          if page.isDescendant(of: child) {
            if let editor, editor.isDescendant(of: child) { bars.append(editor) }
          } else {
            bars.append(child)
          }
        }
        // A list of options has no entry. Its page stands in for the route that it covers.
        if let route = routePage(controller.topViewController)?.viewIfLoaded, route !== page {
          bars.append(page)
          separate.append(route)
        }
        // A split can own the detail's buttons. Follow its column up to
        // the split root, leaving sibling columns to their own publishers.
        guard let split = controller.parent as? UISplitViewController,
          let container = split.viewIfLoaded, root.isDescendant(of: container)
        else { continue }
        let columns = split.children.compactMap(\.viewIfLoaded)
        var branch = root
        while branch !== container, let parent = branch.superview {
          // Beyond a shared parent both columns reach the same controls.
          guard visitedSplitParents.insert(ObjectIdentifier(parent)).inserted else { break }
          for sibling in parent.subviews where sibling !== branch && visible(sibling) {
            if !columns.contains(where: { $0.isDescendant(of: sibling) }) {
              bars.append(sibling)
            }
          }
          branch = parent
        }
      }
      return bars + page()
    }
    return page()
  }
}

private func floatingSearchEditor(_: some UIViewController) -> UIView? { nil }
