import UIKit

extension DialogHost {
  func rawChain() -> [(UInt32, UIViewController)] {
    guard let first = hostController()?.presentedViewController else { return [] }
    return sequence(first: first) { $0.presentedViewController }.compactMap { vc in
      controllerIDs[ObjectIdentifier(vc)].map { ($0, vc) }
    }
  }
  final class Banner: UIView {
    override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
      let hit = super.hitTest(point, with: event)
      return hit === self ? nil : hit
    }
    /// The page, sheet or dialog lists the banner’s elements after its own.
    override var accessibilityElements: [Any]? {
      get { [] }
      set {}
    }
    @available(iOS 17.0, *)
    override var automationElements: [Any]? {
      get { [] }
      set {}
    }
  }
  func bannerOwner(_ banner: Banner, starting: Bool) -> UIViewController? {
    guard let host, let container = banner.superview else { return nil }
    if container === host { return hostController() }
    if let (_, dialog) = dialog(around: container) {
      return starting && isRetiring(dialog) ? nil : dialog
    }
    return routePresentationOwner(host, container, starting)
  }
  /// The dialog that UIKit presents in this view.
  private func dialog(around container: UIView) -> (UInt32, UIViewController)? {
    rawChain().first { $1.presentationController?.containerView === container }
  }
  /// UIKit asks the page for the whole document and each presented view for its own subtree.
  func banners(over root: UInt32?) -> [UInt32] {
    banners().filter { id in
      guard let container = controllers[id]?.viewIfLoaded?.superview, container.window != nil
      else { return false }
      if let (dialog, _) = dialog(around: container) { return dialog == root }
      guard let root else { return container === host }
      return container !== host && container.tag == Int(root)
    }
  }
  func bannerPlacement(_ id: UInt32, in host: SessionView, on owner: UIViewController)
    -> (UIView, CGRect)?
  {
    var parent = host.snapshot?.parent(id) ?? -1
    while let node = UInt32(exactly: parent) {
      // A queued show can outlive its dialog. Never move that banner onto the page.
      if let panel = controllers[node], !(panel.viewIfLoaded is Banner) {
        guard stands(node), let surface = panel.presentationController?.containerView else {
          return nil
        }
        // The sheet clips its content. Its presentation container spans the document.
        return (surface, host.convert(host.contentRect, to: surface))
      }
      parent = host.snapshot?.parent(node) ?? -1
    }
    if let page = (owner as? UINavigationController)?.topViewController?.viewIfLoaded
      as? SceneContent, page.host === host
    {
      return (page, page.bounds)
    }
    return (host, host.bounds)
  }
  /// A rotation moves the document in the window. The scene for its new size comes after that.
  func placeBanners(_ host: SessionView) {
    for id in presented.keys {
      guard let banner = controllers[id]?.viewIfLoaded as? Banner, let container = banner.superview,
        dialog(around: container) != nil
      else { continue }
      banner.frame = host.convert(host.contentRect, to: container)
    }
  }
  private func banners() -> [UInt32] {
    presented.filter { controllers[$0.key]?.viewIfLoaded is Banner }
      .sorted { $0.value.seq < $1.value.seq }.map(\.key)
  }
  private func presentedDialogs() -> [UInt32] {
    rawChain().compactMap { id, vc in !vc.isBeingDismissed && presented[id] != nil ? id : nil }
  }
  func presentedChain() -> [UInt32] { banners() + presentedDialogs() }
  /// A banner shares shortcuts with its enclosing dialog or page. A dialog above blocks both.
  func hearsShortcuts(_ dialog: UInt32?) -> Bool {
    let top = presentedDialogs().last
    if dialog == top { return true }
    guard let dialog, presented[dialog] != nil,
      let banner = controllers[dialog]?.viewIfLoaded as? Banner, banner.window != nil
    else { return false }
    return frontmost(banner)
  }
  private func frontmost(_ banner: Banner) -> Bool {
    guard let front = owner() else { return false }
    let page = (front as? UINavigationController)?.topViewController ?? front
    return bannerOwner(banner, starting: false) === page
  }
  func parent(_ id: UInt32) -> UIView? {
    guard let r = row(id) else { return nil }
    return r.kind == 1 || r.kind == 3 ? controllers[id]?.view ?? storage : storage
  }
  func hostController() -> UIViewController? {
    var responder: UIResponder? = host
    while responder != nil && !(responder is UIViewController) { responder = responder?.next }
    return responder as? UIViewController
  }
  func presents(_ controller: UIViewController) -> Bool {
    controllerIDs[ObjectIdentifier(controller)] != nil
  }
  func coversAccessibility(of presenter: UIViewController?) -> Bool {
    guard let presented = presenter?.presentedViewController, !presented.isBeingDismissed,
      controllerIDs[ObjectIdentifier(presented)] != nil
    else { return false }
    return presented is UIAlertController
      || presented.viewIfLoaded?.accessibilityViewIsModal == true
  }
  func exposesLiveText(_ id: UInt32) -> Bool {
    guard let controller = controllers[id], !(controller is UIAlertController),
      let view = controller.viewIfLoaded, view.window != nil
    else { return false }
    if let banner = view as? Banner { return frontmost(banner) }
    return controller.presentingViewController != nil && !controller.isBeingDismissed
  }
  func dialogOrigin(_ id: UInt32, _ frame: CGRect) -> CGPoint {
    guard let panel = controllers[id] as? ContentController else { return .zero }
    let covers = panel.modalPresentationStyle == .overFullScreen
    guard covers, let host, panel.view is SceneContent else {
      return covers || panel.lastLayout != nil ? frame.origin : .zero
    }
    // The modal fills the window. The engine laid the dialog out in the document's viewport.
    let document = host.contentRect
    return host.convert(frame.offsetBy(dx: document.minX, dy: document.minY).origin, to: nil)
  }
  /// Dismissing a dialog also closes the banners of every sheet it presents.
  func closeBanners(over controller: UIViewController) {
    let closing = Array(sequence(first: controller, next: \.presentedViewController))
    for id in banners() {
      if let over = controllers[id]?.viewIfLoaded?.superview.flatMap(dialog(around:)),
        closing.contains(over.1)
      {
        close(id, timing: .afterPostedTurn)
      }
    }
  }
}

@MainActor private func routePresentationOwner(_: some UIView, _: UIView, _: Bool)
  -> UIViewController?
{ nil }
