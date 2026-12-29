import LinkPresentation
import UIKit

@MainActor private func barPopoverSource(_ item: some UIBarButtonItem)
  -> UIPopoverPresentationControllerSourceItem
{ item }

@MainActor func shareCommands(_: SessionView) -> AppleShareDecoder {
  AppleShareDecoder()
}

extension SessionView {
  @inline(__always) fileprivate func observeShare<T>(_: T, _: UIActivityViewController?) {}

  @inline(__always) fileprivate func sharingBarItem<T>(_: T, in _: UIWindow) -> (
    UIViewController, UIBarButtonItem
  )? { nil }
}

/// What the sheet shows for an item: the chosen preview, or else the item itself.
@MainActor func shareMetadata(_ value: Any?, _ title: String, _ preview: UIImage?)
  -> LPLinkMetadata?
{
  guard !title.isEmpty || preview != nil else { return nil }
  let metadata = LPLinkMetadata()
  if !title.isEmpty { metadata.title = title }
  if let url = value as? URL {
    metadata.originalURL = url
    metadata.url = url
  }
  if let image = preview ?? (value as? UIImage) {
    let provider = NSItemProvider(object: sharePreview(image))
    if !title.isEmpty { provider.suggestedName = title }
    metadata.imageProvider = provider
    metadata.iconProvider = provider
  }
  return metadata
}

@MainActor private final class ActivityItem: NSObject, UIActivityItemSource {
  let value: Any
  let title: String
  let preview: UIImage?

  init(_ value: Any, _ title: String, _ preview: UIImage?) {
    self.value = value
    self.title = title
    self.preview = preview
  }

  func activityViewControllerLinkMetadata(_: UIActivityViewController) -> LPLinkMetadata? {
    shareMetadata(value, title, preview)
  }

  func activityViewControllerPlaceholderItem(_: UIActivityViewController) -> Any { value }

  func activityViewController(
    _: UIActivityViewController, itemForActivityType _: UIActivity.ActivityType?
  ) -> Any? { value }

  func activityViewController(
    _: UIActivityViewController, subjectForActivityType _: UIActivity.ActivityType?
  ) -> String { title }
}

extension AppleShareDecoder {
  @MainActor mutating func apply(_ host: SessionView, _ kind: UInt32, _ argument: UInt32) {
    let request = read(kind, argument)
    guard kind == 15 else { return }
    let ticket = takeTicket()
    guard let request, let (presenter, sheet) = request.activity(in: host) else {
      host.observeShare(ticket, nil)
      AppleShareDecoder.refused()
      return
    }
    host.observeShare(ticket, sheet)
    presenter.present(sheet, animated: true)
  }
}

extension AppleShareDecoder.Request {
  @MainActor func activity(in host: SessionView) -> (UIViewController, UIActivityViewController)? {
    guard let window = host.window, !window.isHidden, var items = initialItems() else { return nil }
    func mounted(_ id: UInt32) -> UIView? { host.mountedPictureView(id, in: window) }
    var owner = origin.flatMap(mounted)
    var source = owner.flatMap { visible($0, in: window) ? $0 : nil }
    var views: [UIView] = []
    for id in pictures {
      guard let view = mounted(id), pictureReady(view) else { return nil }
      views.append(view)
      if owner == nil { owner = view }
      if source == nil, visible(view, in: window) { source = view }
    }
    guard !items.isEmpty || !views.isEmpty else { return nil }
    var shown: UIView?
    if let id = preview.node {
      guard let view = mounted(id), pictureReady(view) else { return nil }
      shown = view
    }
    let bar = origin.flatMap { host.sharingBarItem($0, in: window) }
    var responder: UIResponder? = source ?? owner ?? host
    while let next = responder, !(next is UIViewController) { responder = next.next }
    guard let presenter = bar?.0 ?? (responder as? UIViewController),
      let container = presenter.viewIfLoaded, container.window === window,
      !presenter.isBeingDismissed, !presenter.isBeingPresented,
      presenter.presentedViewController == nil
    else { return nil }
    for view in views {
      items.append(renderSharePicture(view))
    }
    let picture = shown.map(renderSharePicture)
    let sheet =
      excerpt.sheet(items, title, picture)
      ?? UIActivityViewController(
        activityItems: items.map { ActivityItem($0, title, picture) }, applicationActivities: nil)
    if let popover = sheet.popoverPresentationController {
      anchor(popover, in: container, source: source, button: bar?.1)
    }
    return (presenter, sheet)
  }

  @MainActor private func visible(_ source: UIView, in container: UIView) -> Bool {
    var rect = source.bounds
    var view = source
    while view !== container {
      guard let parent = view.superview else { return false }
      rect = view.convert(rect, to: parent)
      if parent.clipsToBounds || parent is UIScrollView {
        rect = rect.intersection(parent.bounds)
        if rect.isEmpty { return false }
      }
      view = parent
    }
    return container.bounds.intersects(rect)
  }

  @MainActor func anchor(
    _ popover: UIPopoverPresentationController, in container: UIView,
    source: UIView?, button: UIBarButtonItem?
  ) {
    if let button {
      popover.sourceItem = barPopoverSource(button)
    } else if let source {
      popover.sourceItem = source
    } else {
      popover.sourceView = container
      popover.sourceRect = CGRect(
        x: container.bounds.midX, y: container.bounds.midY, width: 1, height: 1)
      popover.permittedArrowDirections = []
    }
  }
}

/// Keep the preview small. The selected service still receives the original picture.
@MainActor func sharePreview(_ image: UIImage) -> UIImage {
  let length = max(image.size.width, image.size.height)
  guard length * image.scale > 192 else { return image }
  let ratio = 192 / length
  let size = CGSize(
    width: max(1, round(image.size.width * ratio)), height: max(1, round(image.size.height * ratio))
  )
  let format = UIGraphicsImageRendererFormat.preferred()
  format.scale = 1
  return UIGraphicsImageRenderer(size: size, format: format).image { _ in
    image.draw(in: CGRect(origin: .zero, size: size))
  }
}
