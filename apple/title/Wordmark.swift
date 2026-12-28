import UIKit

private final class Wordmark: UIImageView, ProjectedTitle {
  var previous: UIView?
  var source = ""

  override var intrinsicContentSize: CGSize {
    guard let size = image?.size, size.height > 0 else { return .zero }
    return CGSize(width: 24 * size.width / size.height, height: 24)
  }

  override func sizeThatFits(_ size: CGSize) -> CGSize { intrinsicContentSize }
}

// An image source can change without a new chrome or button row.
@MainActor
func refreshWordmarks(_ host: SessionView, _ ancestors: Set<UInt32>, _ itemRoutes: Set<UInt32>) {
  for route in ancestors where !itemRoutes.contains(route) {
    guard let entry = host.entryByNode[route], let row = host.chrome(route),
      row.header != 0, ancestors.contains(row.header), let page = host.controllers[entry.visit]
    else { continue }
    projectWordmark(host, page, row)
  }
}

@MainActor
func projectWordmark(_ host: SessionView, _ c: UIViewController, _ row: ExactSceneChrome?) {
  let item = c.navigationItem
  let current = item.titleView as? Wordmark
  if let row, row.bar != 2, row.title_mode == 0, row.header != 0,
    let scene = host.snapshot, !arrangementOwnsBar(host, c),
    !(item.titleView is UISegmentedControl && item.titleView is any ProjectedTitle)
  {
    for group in scene.children(row.header) where !scene.displayNone(group) {
      let pair = scene.children(group)
      guard pair.count == 2, !pair.contains(where: scene.displayNone),
        scene.row(pair[1], .heading) as ExactSceneHeading? != nil,
        scene.row(pair[0], .label) as ExactSceneLabel? != nil, scene.name(pair[0]).isEmpty
      else { continue }
      let source = host.currentImageSource(scene, pair[0])
      guard source.hasPrefix("assets/") else { continue }
      if let current, current.source == source {
        current.accessibilityLabel = item.title
        return
      }
      let view = Wordmark()
      view.source = source
      view.contentMode = .scaleAspectFit
      view.tintColor = .label
      view.isAccessibilityElement = true
      view.accessibilityTraits = .header
      view.accessibilityLabel = item.title
      setTitleView(item, view)
      let scale = host.traitCollection.displayScale
      // The decoder limits the longest edge. Allow for the bar width even before layout.
      let pixels = CGSize(width: max(96, host.bounds.width) * scale, height: 24 * scale)
      host.imageLoader.loadAsset(source, pixels: pixels) {
        [weak view, weak item] result in
        guard let view, let item, item.titleView === view else { return }
        guard case .success(let loaded) = result else {
          setTitleView(item, nil)
          return
        }
        view.image = loaded.image.withRenderingMode(.alwaysTemplate)
        view.sizeToFit()
        view.superview?.setNeedsLayout()
      }
      return
    }
  }
  if current != nil { setTitleView(item, nil) }
}
