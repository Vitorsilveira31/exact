import AppKit

/// Assemble a single acknowledged command before entering the system picker.
@MainActor final class MacShare: NSObject, @MainActor NSSharingServicePickerDelegate {
  /// Whether a toolbar item needs a view of its own, so that the picker can open beside it.
  static let anchorsItems = true

  private var decoder = AppleShareDecoder()
  private var subject = ""
  private(set) var picker: NSSharingServicePicker?

  func apply(_ host: SessionView, _ kind: UInt32, _ arg: UInt32) {
    let request = decoder.read(kind, arg)
    guard kind == 15 else { return }
    guard let request, present(request, in: host) else {
      AppleShareDecoder.refused()
      return
    }
  }

  private func present(_ request: AppleShareDecoder.Request, in host: SessionView) -> Bool {
    guard let owner = macInputWindow(host), let content = owner.contentView else { return false }
    func mounted(_ id: UInt32) -> NSView? {
      guard let view = host.views[id], view.window === owner, !view.isHiddenOrHasHiddenAncestor,
        !view.bounds.isEmpty, host.snapshot?.node(id) != nil
      else { return nil }
      return view
    }
    guard var items = request.initialItems() else { return false }
    for id in request.pictures {
      guard let view = mounted(id), macPictureReady(view),
        let pixels = view.bitmapImageRepForCachingDisplay(in: view.bounds)
      else { return false }
      view.cacheDisplay(in: view.bounds, to: pixels)
      let image = NSImage(size: view.bounds.size)
      image.addRepresentation(pixels)
      if !request.title.isEmpty { image.accessibilityDescription = request.title }
      items.append(image)
    }
    guard !items.isEmpty else { return false }
    // Capturing a picture can run layout. Choose the anchor after the last capture.
    func anchor(_ id: UInt32) -> (NSView, NSRect)? {
      guard let view = mounted(id) else { return nil }
      let rect = view.visibleContentBounds
      return rect.isEmpty ? nil : (view, rect)
    }
    let toolbar = owner.toolbar?.delegate as? MacToolbarHost
    let source =
      request.origin.flatMap { anchor($0) ?? toolbar?.anchor($0, over: content) }
      ?? request.pictures.lazy.compactMap(anchor).first
    let (view, rect) =
      source ?? (
        content, NSRect(x: content.bounds.midX, y: content.bounds.midY, width: 1, height: 1)
      )
    let next = NSSharingServicePicker(items: items)
    next.delegate = self
    subject = request.title
    picker = next
    next.show(relativeTo: rect, of: view, preferredEdge: .minY)
    return true
  }

  func sharingServicePicker(
    _ sender: AppKit.NSSharingServicePicker, didChoose service: NSSharingService?
  ) {
    guard sender === picker else { return }
    if !subject.isEmpty { service?.subject = subject }
    picker = nil
    subject = ""
  }
}

extension MacToolbarHost {
  /// The button of a projected control. An item in the overflow menu has no view in the window, so
  /// its picker opens under the trailing end of the toolbar.
  fileprivate func anchor(_ id: UInt32, over content: NSView) -> (NSView, NSRect)? {
    guard let item = toolbar.items.first(where: { $0.tag == Int(id) }) else { return nil }
    if item.isVisible, let view = item.view, view.window != nil, !view.bounds.isEmpty {
      return (view, view.bounds)
    }
    guard let window = content.window else { return nil }
    let page = content.convert(window.contentLayoutRect, from: nil)
    let trailing = NSApp.userInterfaceLayoutDirection == .rightToLeft ? page.minX : page.maxX - 1
    let top = content.isFlipped ? page.minY : page.maxY - 1
    return (content, NSRect(x: trailing, y: top, width: 1, height: 1))
  }
}
