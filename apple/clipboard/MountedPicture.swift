import UIKit

extension SessionView {
  func mountedPictureView(_ id: UInt32, in window: UIWindow) -> UIView? {
    guard let view = views[id], view.window === window, !view.bounds.isEmpty,
      snapshot?.node(id) != nil
    else { return nil }
    var parent: UIView? = view
    while let next = parent {
      if next.isHidden || next.alpha <= 0 { return nil }
      parent = next.superview
    }
    return view
  }

  func clipboardPNG(_ id: UInt32) -> Data? {
    // A fullscreen route is in the window while this view is out of it.
    guard let window = views[id]?.window, let view = mountedPictureView(id, in: window),
      pictureReady(view)
    else { return nil }
    return renderSharePicture(view).pngData()
  }
}

@MainActor func pictureReady(_ view: UIView) -> Bool {
  guard let image = view as? UIImageView else { return true }
  return resolvedSceneImage(image) != nil
}

@MainActor func renderSharePicture(_ view: UIView) -> UIImage {
  let format = UIGraphicsImageRendererFormat.preferred()
  format.scale = view.traitCollection.displayScale
  return UIGraphicsImageRenderer(bounds: view.bounds, format: format).image { context in
    if !view.drawHierarchy(in: view.bounds, afterScreenUpdates: true) {
      context.cgContext.clear(view.bounds)
      view.layer.render(in: context.cgContext)
    }
  }
}

@MainActor @inline(__always)
private func resolvedSceneImage<T: UIImageView>(_ view: T) -> UIImage? { view.image }
