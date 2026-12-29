import UIKit

// What the uniform renderer's pages ask of UIKit (LLP 1172.023.007 D11, D15).

typealias PlatformView = UIView
let uniformDepth = -CGFloat(1 << 20)
/// Whether a link that is not paused always fires.
let uniformLinkIsSteady = true
/// For how many refreshes after a change UIKit still moves what is in a window, as when a bar comes in.
let uniformSettling = 30
/// What says that a window has other colours. Tiles are in sRGB here, whatever the display has.
let uniformDisplayChange: Notification.Name? = nil

extension UniformPages {
  /// Whether the renderer draws what this view shows. UIKit draws every other control itself.
  static func draws(_ view: UIView) -> Bool {
    #if VECTORS
      if view is SceneVectorView { return true }
    #endif
    return view is SceneBox || view is SceneScroll || view is SceneControl
      || view is GlyphTextView || view is UILabel || view is UIImageView
  }

  /// Whether this is the solid ground of a page. UIKit draws it too, under the renderer's layers,
  /// because bars, sheets and the bands around the safe area take their colour from it.
  static func isGround(_ host: SessionView, _ id: UInt32, _ paint: ExactScenePaint) -> Bool {
    guard paint.background_light & paint.background_dark & 255 == 255 else { return false }
    var isPage = (host.snapshot?.parent(id) ?? 0) < 0
    #if NAVIGATION
      isPage = isPage || host.entryByNode[id] != nil
    #endif
    return isPage
  }
}

extension UniformPages {
  /// An app in the background [may not use the GPU](https://developer.apple.com/documentation/metal/gpu_devices_and_work_submission/preparing_your_metal_app_to_run_in_the_background),
  /// and the less memory it holds, the longer iOS keeps it.
  func watch() {
    let center = NotificationCenter.default
    center.addObserver(
      self, selector: #selector(sceneLeft), name: UIScene.didEnterBackgroundNotification,
      object: nil)
    center.addObserver(
      self, selector: #selector(sceneReturns), name: UIScene.willEnterForegroundNotification,
      object: nil)
  }

  @objc private func sceneLeft(_ change: Notification) {
    guard let scene = change.object as? UIScene, scene === host?.window?.windowScene
    else { return }
    leave(with: scene)
    // iOS takes its picture for the app switcher first, and would then suspend the app.
    let app = UIApplication.shared
    let time = app.beginBackgroundTask(withName: "Give back the page's memory")
    DispatchQueue.main.asyncAfter(deadline: .now() + 1) { [weak self] in
      self?.hide()
      app.endBackgroundTask(time)
    }
  }

  @objc private func sceneReturns(_ change: Notification) {
    if let scene = change.object as? UIScene { comeBack(with: scene) }
  }
}

@MainActor func uniformIsOpen(_ host: SessionView) -> Bool { host.session != nil }

@MainActor func uniformDrawings(_ host: SessionView) -> Data {
  #if VECTORS
    return (try? host.vectorData()) ?? Data()
  #else
    return Data()
  #endif
}

/// The engine's font for a face and a size that its lines of glyphs name.
let uniformFont: UniformFont = { exact_session_font_ref($0, $1, $2) }

@MainActor func uniformLink(_ host: SessionView, _ target: Any, _ step: Selector)
  -> CADisplayLink
{
  CADisplayLink(target: target, selector: step)
}

/// The views that show a page or a sheet of their own, by the node that each shows.
@MainActor func uniformParts(_ host: SessionView) -> [UInt32: UIView] {
  var parts: [UInt32: UIView] = [:]
  #if NAVIGATION
    for (node, entry) in host.entryByNode {
      if let view = host.controllers[entry.visit]?.viewIfLoaded { parts[node] = view }
    }
  #endif
  #if ALERTS
    for (node, controller) in host.dialogues.controllers {
      if let view = controller.viewIfLoaded, host.dialogues.parent(node) === view {
        parts[node] = view
      }
    }
  #endif
  return parts
}

/// The view that a part is drawn in, and where the corner of the part's node is in it.
@MainActor func uniformHome(_ host: SessionView, _ top: UInt32, _ view: UIView)
  -> (UIView, CGPoint?)
{
  guard let node = top == 0 ? host.mountedRoots.first : top else { return (view, nil) }
  // A page's own view holds its ground. A scroll view would move the drawing.
  if let own = host.views[node], !(own is UIScrollView), own !== view, own.isDescendant(of: view) {
    return (own, .zero)
  }
  // The ground of a scroll view is a layer beside it, and what does not scroll is drawn over that.
  if let ground = host.layers[node], ground.zPosition >= uniformDepth {
    ground.zPosition = uniformDepth - 1
  }
  return (view, host.placement(node)?.1.origin)
}

/// The host gives each picture itself.
@MainActor func uniformOffer(_ host: SessionView) {}

@MainActor func uniformLayer(_ view: UIView) -> CALayer? { view.layer }

/// How much farther than the scene says a scroller's view goes, or nil for any other view.
@MainActor func uniformOverhang(_ host: SessionView, _ id: UInt32, _ view: UIView)
  -> UIEdgeInsets?
{
  guard view is UIScrollView, !(view is UITextView), let frame = host.placement(id)?.1
  else { return nil }
  let at = view.frame
  return UIEdgeInsets(
    top: frame.minY - at.minY, left: frame.minX - at.minX, bottom: at.maxY - frame.maxY,
    right: at.maxX - frame.maxX)
}

/// The layer that a scroller moves with what it holds, and how far it has scrolled.
@MainActor func uniformMoved(_ view: UIView) -> (CALayer, CGPoint)? {
  (view as? UIScrollView).map { ($0.layer, $0.contentOffset) }
}

/// The host's own scroll view says itself when it has moved. An observer of its offset costs a
/// frame 0.08 ms on an iPad with an M1.
@MainActor func uniformScrollHook(_ scroll: SceneScroll) {
  guard let host = scroll.host else { return }
  UniformPages.of(host)?.scrolled(UInt32(clamping: scroll.tag), view: scroll)
}

@MainActor func uniformFollow(_ view: UIView, _ moved: @escaping @MainActor (UIView) -> Void)
  -> NSObjectProtocol?
{
  if view is SceneScroll { return nil }
  return (view as? UIScrollView)?.observe(\.contentOffset) { scroll, _ in
    MainActor.assumeIsolated { moved(scroll) }
  }
}

@MainActor func uniformLook(_ host: SessionView, _ view: UIView, _ last: UniformLook?)
  -> UniformLook
{
  let traits = view.traitCollection
  return UniformLook(
    scale: traits.displayScale, dark: traits.userInterfaceStyle == .dark,
    ground: uniformGround(host, view))
}

@MainActor private func uniformGround(_ host: SessionView, _ view: UIView) -> UInt32 {
  var at: UIView? = view
  while let view = at {
    if let colour = view.backgroundColor?.resolvedColor(with: view.traitCollection) {
      var (red, green, blue, alpha) = (CGFloat(), CGFloat(), CGFloat(), CGFloat())
      guard colour.getRed(&red, green: &green, blue: &blue, alpha: &alpha) else { return 0 }
      if alpha == 1 { return uniformColour(red, green, blue) }
      if alpha > 0 { return 0 }
    }
    at = view === host ? nil : view.superview
  }
  return 0
}

extension ExactScenePaint {
  /// Leaves the corners, which also clip what is in the box.
  mutating func removeInk() {
    (background_light, background_dark) = (0, 0)
    (top, right, bottom, left) = (0, 0, 0, 0)
  }
}

/// The layer of a text view. It holds a selection, and no picture while there is none.
final class UniformTextLayer: CALayer {
  private var view: GlyphTextView? { delegate as? GlyphTextView }
  override func display() {
    if view?.selectedRange == nil { contents = nil } else { super.display() }
  }
  override func draw(in context: CGContext) { view?.drawSelection(in: context) }
}
