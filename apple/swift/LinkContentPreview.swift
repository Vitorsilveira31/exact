import UIKit

private final class VisiblePreview {
  static let key = NSObject()
  weak var controller: LinkContentPreview?
}

@MainActor func refreshLinkContent(_ host: SessionView) {
  let key = Unmanaged.passUnretained(VisiblePreview.key).toOpaque()
  (objc_getAssociatedObject(host, key) as? VisiblePreview)?.controller?.refresh?()
}

@MainActor private final class LinkContentPreview: UIViewController {
  var commit: (() -> Void)?
  var refresh: (() -> Void)?
  private let stack = UIStackView()
  private(set) var displayed: [String]?
  private(set) var dismissed = false

  func attach(_ host: SessionView) {
    let visible = VisiblePreview()
    visible.controller = self
    let key = Unmanaged.passUnretained(VisiblePreview.key).toOpaque()
    objc_setAssociatedObject(host, key, visible, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  override func loadView() {
    stack.axis = .vertical
    stack.spacing = 6
    stack.isLayoutMarginsRelativeArrangement = true
    stack.layoutMargins = UIEdgeInsets(top: 16, left: 16, bottom: 16, right: 16)
    stack.backgroundColor = .systemBackground
    view = stack
  }

  override func viewDidDisappear(_ animated: Bool) {
    super.viewDidDisappear(animated)
    dismissed = true
    refresh = nil
    commit = nil
  }

  func display(_ lines: [String]?) {
    guard displayed != lines else { return }
    loadViewIfNeeded()
    displayed = lines
    for view in stack.arrangedSubviews { view.removeFromSuperview() }
    for text in lines ?? [] {
      let label = UILabel()
      label.text = text
      label.font = .preferredFont(forTextStyle: .body)
      label.numberOfLines = 0
      label.preferredMaxLayoutWidth = 300
      stack.addArrangedSubview(label)
    }
    preferredContentSize = stack.systemLayoutSizeFitting(UIView.layoutFittingCompressedSize)
  }
}

@MainActor private func content(_ scene: Snapshot, _ id: UInt32) -> [String] {
  var lines = [String]()
  var pending = Array(scene.children(id).reversed())
  while let child = pending.popLast() {
    let authored: ExactSceneAuthored? = scene.row(child, .authored)
    if (authored?.state ?? 0) & SceneState.displayNone != 0 { continue }
    if scene.node(child)?.kind == SceneKind.text.rawValue {
      lines.append(scene.text(child))
    } else {
      pending.append(contentsOf: scene.children(child).reversed())
    }
  }
  return lines
}

@MainActor func linkProviders(
  _ host: SessionView, _ link: LinkMenu, _ opening: LinkMenu.PreviewID,
  _ actions: @escaping LinkMenu.Provider
) -> LinkProviders {
  guard let scene = host.snapshot, (scene.row(link.id, .href) as ExactSceneHref?) != nil,
    let menu = link.source(host),
    let id = scene.children(menu.node).first(where: {
      let part: ExactSceneDialogPart? = scene.row($0, .dialogpart)
      return part?.owner == menu.node && part?.part == 4 && part?.preferred == 1
    }), let row = scene.node(id)
  else { return (actions, nil) }

  @MainActor func current(_ host: SessionView, _ link: LinkMenu) -> [String]? {
    guard let live = host.snapshot, opening.matches(link, live),
      let part: ExactSceneDialogPart = live.row(id, .dialogpart),
      part.owner == menu.node, part.part == 4, part.preferred == 1,
      live.parent(id) == Int64(menu.node), live.acceptsTarget(id, generation: row.generation),
      let root = live.node(menu.node), let node = live.node(id),
      (root.flags | node.flags) & SceneFlag.authoredInert == 0,
      node.flags & SceneFlag.disabled == 0, !menuHidden(live, menu.node), !menuHidden(live, id)
    else { return nil }
    return content(live, id)
  }

  // UIKit may ask for either provider first, including while the aim is in flight.
  var waiting: [([UIMenuElement]) -> Void] = []
  var result: [UIMenuElement]?
  let once: LinkMenu.Provider = { [weak host, weak link] complete in
    guard let host, let link, let live = host.snapshot, opening.matches(link, live)
    else { return complete([]) }
    if let result { return complete(result) }
    waiting.append(complete)
    guard waiting.count == 1 else { return }
    actions { items in
      result = items
      let pending = waiting
      waiting.removeAll()
      for callback in pending { callback(items) }
    }
  }
  var committed = false
  return (
    once,
    { [weak host, weak link] in
      guard let host, let link, current(host, link) != nil else { return nil }
      let controller = LinkContentPreview()
      var pending = false
      once { [weak host, weak link, weak controller] items in
        guard let host, let link, let controller, !controller.dismissed,
          let live = host.snapshot,
          opening.matches(link, live)
        else { return }
        guard !items.isEmpty, let lines = current(host, link) else {
          if pending { link.dismissMenu() }
          return
        }
        controller.attach(host)
        controller.refresh = { [weak host, weak link, weak controller] in
          guard let host, let link else { return }
          controller?.display(current(host, link))
        }
        controller.display(lines)
        controller.commit = { [weak host, weak link, weak controller] in
          guard !committed, let host, let link, let shown = controller?.displayed,
            current(host, link) == shown,
            let target = host.snapshot?.nativeTarget(id)
          else { return }
          committed = true
          host.nativeInput(target, .activate)
        }
      }
      pending = result == nil
      return pending || controller.displayed != nil ? controller : nil
    }
  )
}

extension SessionView {
  func contextMenuInteraction(
    _ interaction: UIContextMenuInteraction,
    willPerformPreviewActionForMenuWith configuration: UIContextMenuConfiguration,
    animator: UIContextMenuInteractionCommitAnimating
  ) {
    guard let link = interaction as? LinkMenu, let scene = snapshot,
      let opening = configuration.identifier as? LinkMenu.PreviewID, opening.matches(link, scene),
      let controller = animator.previewViewController as? LinkContentPreview
    else { return }
    controller.commit?()
  }
}
