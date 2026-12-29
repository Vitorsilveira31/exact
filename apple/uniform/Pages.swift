import ObjectiveC
import QuartzCore

/// Gives a `CTFont` for a session, the index of a face in its engine and the bits of a size.
typealias UniformFont =
  @convention(c) (UnsafeMutableRawPointer?, UInt32, UInt32) -> UnsafeRawPointer?

/// Shows each page as the uniform renderer draws it (LLP 1172.023.007 D11), below what the page's
/// view holds. The views keep input, scrolling, accessibility and what is the platform's, and draw
/// nothing else. What a scroller holds is drawn in the layer that its view moves.
@MainActor final class UniformPages: NSObject {
  private final class Part {
    weak var view: PlatformView?
    /// The view that the drawing is in, over that view's own colour.
    weak var home: PlatformView?
    let root = CALayer()
    /// How much farther than the view the drawing goes to each side, for what overflows its box.
    let beyond: CGFloat
    init(_ view: PlatformView, beyond: CGFloat = 0) {
      self.view = view
      self.beyond = beyond
      root.anchorPoint = .zero
      root.zPosition = uniformDepth
    }
  }
  /// How many refreshes after a change look for a page or a sheet that the platform has yet to put up.
  private static let patience = 30
  /// The most views that move with a drawing of their own, and the points that each goes beyond its box.
  private static let mostMoving = 32
  private static let overflow: CGFloat = 48

  private let view: UnsafeMutableRawPointer
  /// The parts by the node that each shows, or 0 for what is in no page and no sheet.
  private var parts: [UInt32: Part]
  private var carried: [UInt32: (PlatformView, NSObjectProtocol?)] = [:]
  private(set) weak var host: SessionView?
  private var link: CADisplayLink?
  private var left = 0
  /// The last look that a part was drawn with.
  private var last: UniformLook?
  /// Whether the views hold a scene that is not laid out yet. They scroll while it is applied.
  private var applying = false
  /// When a scroll last refreshed the pages.
  private var scrolledAt: CFTimeInterval = 0
  /// What this went into the background with, until that is back or gone. Nothing may draw there.
  private weak var away: AnyObject?
  /// Whether memory is to be given back soon.
  private var tidies = false
  private var given: [String: CGImage] = [:]

  private static let key = UnsafeRawPointer(bitPattern: 0x4341_4E4F)!

  static func held(_ host: SessionView) -> UniformPages? {
    objc_getAssociatedObject(host, key) as? UniformPages
  }

  static func of(_ host: SessionView) -> UniformPages? {
    if let pages = held(host) { return pages }
    guard uniformIsOpen(host), let pages = UniformPages(host) else { return nil }
    objc_setAssociatedObject(host, key, pages, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return pages
  }

  static func close(_ host: SessionView) {
    held(host)?.link?.invalidate()
    objc_setAssociatedObject(host, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  private init?(_ host: SessionView) {
    let page = Part(host)
    guard let view = exact_uniform_open(Unmanaged.passUnretained(page.root).toOpaque())
    else { return nil }
    self.view = view
    self.host = host
    parts = [0: page]
    super.init()
    uniformDrawings(host).withUnsafeBytes {
      guard $0.count > 0, let bytes = $0.baseAddress else { return }
      exact_uniform_drawings(view, bytes.assumingMemoryBound(to: UInt8.self), $0.count)
    }
    // The link holds this object until `close`.
    link = uniformLink(host, self, #selector(step))
    link?.isPaused = true
    link?.add(to: .main, forMode: .common)
    if let name = uniformDisplayChange {
      NotificationCenter.default.addObserver(
        self, selector: #selector(displayChanged), name: name, object: nil)
    }
    watch()
  }

  /// Draws what is left, and nothing from then on.
  func leave(with scene: AnyObject) {
    finish()
    away = scene
    link?.isPaused = true
  }

  /// Lets the system have the memory of what is drawn, unless it is on the screen again.
  func hide() {
    if away != nil { exact_uniform_hide(view) }
  }

  /// Shows what is up again, with what changed since it left with `scene`.
  func comeBack(with scene: AnyObject) {
    guard away === scene else { return }
    away = nil
    finish()
  }

  @objc private func displayChanged() { refresh() }

  deinit {
    for part in parts.values { part.root.removeFromSuperlayer() }
    exact_uniform_close(view)
  }

  func apply(_ revision: Revision, _ snapshot: Snapshot) {
    applying = true
    if let session = host?.session { exact_uniform_fonts(view, session, uniformFont) }
    if takes(revision.raw) { return }
    guard let whole = exact_snapshot_whole(snapshot.raw) else { return }
    _ = takes(whole)
    exact_revision_release(whole)
  }

  private func takes(_ revision: UnsafeMutableRawPointer) -> Bool {
    exact_uniform_apply(view, exact_revision_header(revision), revision, exact_revision_rows)
  }

  /// Gives a picture to the images that name `source`.
  func give(_ source: String, _ image: CGImage) {
    guard given[source] !== image else { return }
    given[source] = image
    var source = source
    source.withUTF8 {
      exact_uniform_picture(
        view, $0.baseAddress, $0.count, Unmanaged.passUnretained(image).toOpaque())
    }
    if !applying { refresh() }
  }

  /// Shows the scene that was applied, in the pages and sheets that are up.
  func show() {
    applying = false
    host.map(uniformOffer)
    left = Self.patience
    settle()
  }

  @objc private func step() {
    guard left > 0 else {
      // A scroll has shown this frame already.
      if scrolledAt <= link?.timestamp ?? .infinity { refresh() }
      return
    }
    left -= 1
    settle()
    if left <= Self.patience - uniformSettling,
      parts.values.allSatisfy({ $0.view?.window != nil })
    {
      left = 0
    }
  }

  private func settle() {
    guard let host, host.snapshot != nil else { return }
    var shown = uniformParts(host)
    shown[0] = host
    // Core Animation moves the layer of a view, and with it what is drawn there. A scroll view
    // would scroll it too.
    let nodes = [UInt32](unsafeUninitializedCapacity: Self.mostMoving) {
      $1 = exact_uniform_moving(self.view, $0.baseAddress, $0.count)
    }
    var moving: Set<UInt32> = []
    for node in nodes where shown[node] == nil {
      guard let view = host.views[node], uniformMoved(view) == nil else { continue }
      shown[node] = view
      moving.insert(node)
    }
    for (top, part) in parts
    where shown[top] !== part.view || moving.contains(top) != (part.beyond > 0) {
      part.root.removeFromSuperlayer()
      exact_uniform_part(view, top, nil)
      parts[top] = nil
    }
    for (top, view) in shown {
      if parts[top] == nil {
        let part = Part(view, beyond: moving.contains(top) ? Self.overflow : 0)
        parts[top] = part
        exact_uniform_part(self.view, top, Unmanaged.passUnretained(part.root).toOpaque())
      }
      guard let part = parts[top] else { continue }
      let (home, corner) =
        part.beyond > 0
        ? (view, CGPoint(x: part.beyond, y: part.beyond)) : uniformHome(host, top, view)
      part.home = home
      if let layer = uniformLayer(home), part.root.superlayer !== layer {
        layer.insertSublayer(part.root, at: 0)
      }
      if let corner { exact_uniform_place(self.view, top, Float(corner.x), Float(corner.y)) }
    }
    carry(host)
    refresh()
  }

  private func carry(_ host: SessionView) {
    var gone = carried
    for (id, view) in host.views {
      guard let wider = uniformOverhang(host, id, view), let (layer, to) = uniformMoved(view)
      else { continue }
      if gone.removeValue(forKey: id)?.0 !== view {
        carried[id] = (view, uniformFollow(view) { [weak self] in self?.scrolled(id, view: $0) })
      }
      exact_uniform_carry(
        self.view, id, Unmanaged.passUnretained(layer).toOpaque(), Float(wider.left),
        Float(wider.top), Float(wider.right), Float(wider.bottom))
      exact_uniform_scroll(self.view, id, Float(to.x), Float(to.y))
    }
    for id in gone.keys {
      exact_uniform_carry(self.view, id, nil, 0, 0, 0, 0)
      carried[id] = nil
    }
  }

  func scrolled(_ id: UInt32, view: PlatformView) {
    guard let (_, to) = uniformMoved(view) else { return }
    let changes = exact_uniform_scroll(self.view, id, Float(to.x), Float(to.y))
    guard changes, !applying, link?.isPaused == true || !uniformLinkIsSteady else { return }
    refresh()
    scrolledAt = CACurrentMediaTime()
  }

  /// Draws all of what is up, for a picture of it. The link of a hidden window does not fire.
  func finish() {
    settle()
    let end = CACurrentMediaTime() + 1
    while refresh(), CACurrentMediaTime() < end { usleep(1000) }
  }

  /// Returns whether there is more to draw.
  @discardableResult private func refresh() -> Bool {
    guard let host, away == nil else { return false }
    CATransaction.begin()
    CATransaction.setDisableActions(true)
    defer { CATransaction.commit() }
    var (more, later) = (false, false)
    for (top, part) in parts {
      guard let view = part.view, view.window != nil, !view.bounds.isEmpty else { continue }
      let area = CGRect(origin: .zero, size: view.bounds.size)
        .insetBy(dx: -part.beyond, dy: -part.beyond)
      let size = area.size
      if part.root.bounds.size != size { part.root.frame = area }
      let look = uniformLook(host, part.home ?? view, last)
      last = look
      // What moves has no one colour behind it.
      let ground = part.beyond > 0 ? 0 : look.ground
      let again = exact_uniform_refresh(
        self.view, top, UInt32((size.width * look.scale).rounded()),
        UInt32((size.height * look.scale).rounded()), Float(look.scale), look.dark, ground,
        look.space.map { UnsafeRawPointer(Unmanaged.passUnretained($0).toOpaque()) })
      more = more || again == 1
      later = later || again == 2
    }
    if later, !more { tidy() }
    let rests = !more && left == 0
    if link?.isPaused != rests { link?.isPaused = rests }
    return more
  }

  private func tidy() {
    guard !tidies else { return }
    tidies = true
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.25) { [weak self] in
      guard let self else { return }
      tidies = false
      if exact_uniform_tidy(view) { tidy() }
    }
  }
}

/// How the view that holds a drawing shows it. `ground` is the colour behind it, or 0 where that is
/// not one colour, and `space` has the window's colours, where it says them.
struct UniformLook {
  let scale: CGFloat
  let dark: Bool
  let ground: UInt32
  var space: CGColorSpace? = nil
  /// What `ground` was worked out from.
  var from: [AnyObject] = []
}

/// An opaque colour as 0xRRGGBBAA.
func uniformColour(_ red: CGFloat, _ green: CGFloat, _ blue: CGFloat) -> UInt32 {
  let parts = [red, green, blue].map { UInt32(min(max($0, 0), 1) * 255 + 0.5) }
  return parts.reduce(0) { $0 << 8 | $1 } << 8 | 255
}
