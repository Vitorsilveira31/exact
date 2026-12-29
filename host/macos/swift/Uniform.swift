import AppKit
import IOSurface
import QuartzCore

// What the uniform renderer's pages ask of AppKit (LLP 1172.023.007 D11).

typealias PlatformView = NSView
/// Below every layer that has a `z-index`.
let uniformDepth = -CGFloat(1 << 34)
/// Whether a link that is not paused always fires. That of a covered window does not.
let uniformLinkIsSteady = false
/// For how many refreshes after a change AppKit still moves what is in a window.
let uniformSettling = 2
/// What says that a window shows other colours or pixels, as on another display.
let uniformDisplayChange: Notification.Name? = NSWindow.didChangeBackingPropertiesNotification

extension UniformPages {
  /// A Mac app draws whether its windows are covered or not.
  func watch() {}
}

@MainActor func uniformIsOpen(_ host: SessionView) -> Bool { !host.retired && host.layer != nil }

@MainActor func uniformDrawings(_ host: SessionView) -> Data { macUniformDrawings() }

/// The engine's font for a face and a size that its lines of glyphs name.
let uniformFont: UniformFont = { session, face, size in
  session.flatMap { macTier2FontRef($0, face, size) }
}

@MainActor func uniformLink(_ host: SessionView, _ target: Any, _ step: Selector)
  -> CADisplayLink
{
  host.displayLink(target: target, selector: step)
}

/// The views that show a page or a sheet of their own, by the node that each shows.
@MainActor func uniformParts(_ host: SessionView) -> [UInt32: NSView] {
  var parts = host.routeOwners.panes
  for node in macUniformDialogs(host) where isExternallyHostedAppDialog(host, node) {
    parts[node] = host.views[node]
  }
  return parts
}

/// The view that a part is drawn in, and where the corner of the part's node is in it, if the scene
/// does not say.
@MainActor func uniformHome(_ host: SessionView, _ top: UInt32, _ view: NSView)
  -> (NSView, CGPoint?)
{
  guard top != 0 else { return (view, nil) }
  // A scroll view would move the drawing.
  if let own = host.views[top], !(own is NSScrollView), own.isDescendant(of: view) {
    return (own, .zero)
  }
  return (view, host.snapshot.map { host.placement(top, in: $0).frame.origin })
}

/// Gives the pictures that were decoded before their views were on a page.
@MainActor func uniformOffer(_ host: SessionView) { host.views.values.forEach(offerMacPicture) }

@MainActor func uniformLayer(_ view: NSView) -> CALayer? { view.layer }

/// How much farther than the scene says a scroller's view goes, or nil for any other view.
@MainActor func uniformOverhang(_ host: SessionView, _ id: UInt32, _ view: NSView)
  -> NSEdgeInsets?
{
  uniformScroller(view) == nil ? nil : NSEdgeInsets()
}

/// The layer that a scroller moves with what it holds, and how far it has scrolled.
@MainActor func uniformMoved(_ view: NSView) -> (CALayer, CGPoint)? {
  guard let (clip, document) = uniformScroller(view), let layer = document.layer
  else { return nil }
  let (to, at) = (clip.bounds.origin, document.frame.origin)
  return (layer, CGPoint(x: to.x - at.x, y: to.y - at.y))
}

/// The scroll view says itself when it has moved.
@MainActor func uniformFollow(_: NSView, _: @escaping @MainActor (NSView) -> Void)
  -> NSObjectProtocol?
{
  nil
}

@MainActor func uniformLook(_ host: SessionView, _ view: NSView, _ last: UniformLook?)
  -> UniformLook
{
  var ground: UInt32 = 0
  var from: [AnyObject] = []
  if let window = view.window, window.isOpaque {
    let (colour, appearance) = (window.backgroundColor!, view.effectiveAppearance)
    from = [colour, appearance]
    if let last, last.from.elementsEqual(from, by: ===) {
      ground = last.ground
    } else {
      appearance.performAsCurrentDrawingAppearance {
        guard let colour = colour.usingColorSpace(.sRGB) else { return }
        ground = uniformColour(colour.redComponent, colour.greenComponent, colour.blueComponent)
      }
    }
  }
  return UniformLook(
    scale: view.convertToBacking(NSSize(width: 1, height: 1)).width, dark: host.isDarkAppearance,
    ground: ground, space: view.window?.colorSpace?.cgColorSpace, from: from)
}

/// Puts what the renderer has drawn in a view into pictures of its own, because AppKit's picture of the
/// view leaves out what a GPU has drawn. Returns what the layers held.
@MainActor func uniformStill(_ host: SessionView, _ view: NSView) -> [(CALayer, Any?)] {
  UniformPages.of(host)?.finish()
  var drawn: [(CALayer, Any?)] = []
  var layers = [view.layer].compactMap { $0 }
  while let layer = layers.popLast() {
    layers += layer.sublayers ?? []
    // A view's layer has the view as its delegate, and the renderer's have none.
    guard layer.delegate == nil, let contents = layer.contents,
      CFGetTypeID(contents as CFTypeRef) == IOSurfaceGetTypeID()
    else { continue }
    drawn.append((layer, contents))
    layer.contents = uniformImage(contents as! IOSurfaceRef, view.window?.colorSpace?.cgColorSpace)
  }
  return drawn
}

/// `window` has the colours of a surface that does not say its own.
private func uniformImage(_ surface: IOSurfaceRef, _ window: CGColorSpace?) -> CGImage? {
  IOSurfaceLock(surface, .readOnly, nil)
  defer { IOSurfaceUnlock(surface, .readOnly, nil) }
  let (rows, height) = (IOSurfaceGetBytesPerRow(surface), IOSurfaceGetHeight(surface))
  let bytes = Data(bytes: IOSurfaceGetBaseAddress(surface), count: rows * height)
  let info =
    CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue
  let own = IOSurfaceCopyValue(surface, kIOSurfaceColorSpace)
    .flatMap { CGColorSpace(propertyListPlist: $0) }
  guard let provider = CGDataProvider(data: bytes as CFData), let space = own ?? window
  else { return nil }
  return CGImage(
    width: IOSurfaceGetWidth(surface), height: height, bitsPerComponent: 8, bitsPerPixel: 32,
    bytesPerRow: rows, space: space, bitmapInfo: CGBitmapInfo(rawValue: info), provider: provider,
    decode: nil, shouldInterpolate: false, intent: .defaultIntent)
}
