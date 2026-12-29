import ObjectiveC
import UIKit

/// The backdrop of `backgroundMaterial="progressive-blur"`: what lies behind the box, blurred most
/// at its top and not at all at its bottom, with no tint. UIKit has no public variable blur, so this
/// draws the layers behind the box into a bitmap, blurs that and shows it under the foreground.
///
/// The bitmap must belong to the same frame as the content around it. A scroll behind the box marks
/// it for layout, which runs inside the commit that moves the content. Every other change is caught
/// before the run loop sleeps, ahead of Core Animation's own commit there.
@MainActor
final class ProgressiveBlur {
  private static let token = NSObject()
  private static let key = UnsafeRawPointer(Unmanaged.passUnretained(token).toOpaque())

  /// Blurs behind `view` and draws under its content view.
  static func set(_ view: UIVisualEffectView, _ radius: Float?) {
    let current = objc_getAssociatedObject(view, key) as? ProgressiveBlur
    guard let radius, radius > 0 else {
      guard let current else { return }
      objc_setAssociatedObject(view, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
      current.picture.removeFromSuperlayer()
      return
    }
    let blur = current ?? ProgressiveBlur(view)
    blur.radius = radius
    // The host clears the background before it calls this.
    blur.opaque = false
    if current == nil {
      objc_setAssociatedObject(view, key, blur, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
      blur.observe()
    }
    view.setNeedsLayout()
  }

  static func layout(_ view: UIView) {
    (objc_getAssociatedObject(view, key) as? ProgressiveBlur)?.refresh()
  }

  private weak var view: UIVisualEffectView?
  private var radius: Float = 0
  private var kernel = RowBlur()
  private var slot = 0.0
  private var looks = 0
  private var rechecking = false
  private var drawing = false
  private var missed = false
  private let scrolls = NSMapTable<UIScrollView, NSKeyValueObservation>.weakToStrongObjects()
  private var opaque = false

  // UIKit lays out the content view at the final size while the effect itself is still resizing.
  private let picture = CALayer()

  private init(_ view: UIVisualEffectView) {
    self.view = view
    // A child can take index zero in contentView. Snapshots follow layer order, even at a lower z.
    view.layer.insertSublayer(picture, at: 0)
  }

  private func observe() {
    // Core Animation commits at 2,000,000 in the same activity.
    let observer = CFRunLoopObserverCreateWithHandler(
      nil, CFRunLoopActivity.beforeWaiting.rawValue, true, 1_999_000
    ) { [weak self] observer, _ in
      MainActor.assumeIsolated {
        guard let self else { return CFRunLoopObserverInvalidate(observer) }
        self.settle()
      }
    }
    CFRunLoopAddObserver(CFRunLoopGetMain(), observer, .commonModes)
  }

  private func settle() {
    guard view?.window != nil else { return }
    // Any work on the main thread wakes the run loop, and an assistive app alone can do so hundreds
    // of times a second. Look at most three times in each thirtieth of a second.
    let now = (CFAbsoluteTimeGetCurrent() * 30).rounded(.down)
    if now != slot { (slot, looks) = (now, 0) }
    looks += 1
    if looks <= 3 { refresh() } else { lookAgain() }
  }

  /// All boxes wait for the same instant: the few passes that their timers cause stay within the
  /// next three looks, so the run loop comes to rest.
  private func lookAgain() {
    guard !rechecking else { return }
    rechecking = true
    let next = ((CFAbsoluteTimeGetCurrent() * 30).rounded(.down) + 1) / 30 + 0.001
    let timer = CFRunLoopTimerCreateWithHandler(nil, next, 0, 0, 0) { [weak self] _ in
      MainActor.assumeIsolated { self?.rechecking = false }
    }
    CFRunLoopAddTimer(CFRunLoopGetMain(), timer, .commonModes)
  }

  private func observe(_ found: Set<UIScrollView>) {
    for case let scroll as UIScrollView in scrolls.keyEnumerator().allObjects
    where !found.contains(scroll) {
      scrolls.removeObject(forKey: scroll)
    }
    for scroll in found where scrolls.object(forKey: scroll) == nil {
      let observation = scroll.observe(\.contentOffset) { [weak self] _, _ in
        MainActor.assumeIsolated { self?.view?.setNeedsLayout() }
      }
      scrolls.setObject(observation, forKey: scroll)
    }
  }

  private func refresh() {
    guard let view else { return }
    // `render(in:)` first lays out what needs it, which can include this box.
    guard !drawing else {
      missed = true
      return
    }
    drawing = true
    defer {
      drawing = false
      if missed {
        missed = false
        view.setNeedsLayout()
      }
    }
    let animated = view.layer.animationKeys() != nil
    let size =
      animated ? view.layer.presentation()?.bounds.size ?? view.bounds.size : view.bounds.size
    guard size.width >= 1, size.height >= 1 else {
      if animated { lookAgain() }
      return
    }
    let (width, height) = (size.width.rounded(.up), size.height.rounded(.up))
    kernel.resize(Int(width), Int(height), sigma: radius)
    // `render(in:)` outside a transaction opens one, which wakes the run loop again forever.
    CATransaction.begin()
    CATransaction.setDisableActions(true)
    defer { CATransaction.commit() }
    if opaque != UIAccessibility.isReduceTransparencyEnabled {
      opaque.toggle()
      view.contentView.backgroundColor = opaque ? .systemBackground : nil
      picture.contents = nil
      kernel.fresh = true
    }
    guard !opaque else { return observe([]) }
    if picture.bounds.size != size { picture.frame = CGRect(origin: .zero, size: size) }
    kernel.capture { context in
      context.scaleBy(x: width / size.width, y: height / size.height)
      var backdrop = Backdrop(of: view.layer, in: context)
      backdrop.draw()
      observe(backdrop.scrolls)
      if backdrop.moving { lookAgain() }
    }
    if let image = kernel.blurIfChanged() { picture.contents = image }
  }
}

/// Draws what is painted before `target`, from its nearest opaque ancestor up. The target, its
/// foreground and later siblings are never drawn, so none leaks into its own backdrop.
///
/// `CALayer.render(in:)` drops the ancestors of an iOS 26 glass effect from the picture, so it draws
/// only layers without one inside. This walk covers their containers and paints glass as its tint.
@MainActor
private struct Backdrop {
  let target: CALayer
  let context: CGContext
  private var path: [CALayer] = []
  private var place = CGAffineTransform.identity
  private(set) var scrolls: Set<UIScrollView> = []
  private(set) var moving = false

  init(of target: CALayer, in context: CGContext) {
    (self.target, self.context) = (target, context)
    path.append(target)
    var face = shown(target)
    let bounds = face.bounds
    while let parent = path.last?.superlayer {
      place = place.concatenating(face.place)
      path.append(parent)
      face = shown(parent)
      let area = bounds.applying(place).insetBy(dx: 0.01, dy: 0.01)
      if face.isPlain, face.cornerRadius == 0, face.bounds.contains(area),
        (face.backgroundColor?.alpha ?? 0) >= 1
      {
        break
      }
    }
  }

  mutating func draw() {
    guard path.count > 1, let root = path.last else { return }
    context.concatenate(place.inverted())
    _ = draw(root, shown(root), above: path.count - 1)
  }

  private mutating func shown(_ layer: CALayer) -> CALayer {
    let animated = layer.animationKeys() != nil
    moving = moving || animated
    return animated ? layer.presentation() ?? layer : layer
  }

  /// A border or shadow needs the whole subtree rendered together. Its descendants can still
  /// move between commits, and a scroll must invalidate the picture in the same commit.
  private func canRenderTogether(
    _ layer: CALayer, in visible: CGRect, animated: inout Bool, scrolls: inout [UIScrollView]
  ) -> Bool {
    for child in layer.sublayers ?? [] {
      if child.isHidden { continue }
      let changes = child.animationKeys() != nil
      let face = changes ? child.presentation() ?? child : child
      if child.opacity <= 0, face.opacity <= 0 { continue }
      if child.delegate is UIVisualEffectView { return false }
      let scroll = child.delegate as? UIScrollView
      if !changes, scroll == nil, child.sublayers == nil { continue }
      let clip = face.clipped(visible.applying(face.place.inverted()))
      let intersects = face.bounds.intersects(clip)
      if intersects, let scroll { scrolls.append(scroll) }
      // A box moving into the picture can still be outside it on the first frame.
      if changes, intersects || child.frame.intersects(visible) { animated = true }
      if !clip.isEmpty, !canRenderTogether(child, in: clip, animated: &animated, scrolls: &scrolls)
      {
        return false
      }
    }
    return true
  }

  /// Draws `layer` in its own coordinates. `above` is its index in `path`, or nil off the path.
  /// True once the walk reached the target, after which nothing else is behind it.
  private mutating func draw(_ model: CALayer, _ layer: CALayer, above: Int?) -> Bool {
    if let scroll = model.delegate as? UIScrollView,
      layer.bounds.intersects(layer.clipped(context.boundingBoxOfClipPath))
    {
      scrolls.insert(scroll)
    }
    if above == nil {
      let visible = context.boundingBoxOfClipPath
      let effect = model.delegate as? UIVisualEffectView
      if effect == nil, model.sublayers?.isEmpty ?? true || !layer.isPlain {
        let spread = layer.shadowOpacity > 0 ? 3 * layer.shadowRadius + 32 : 0
        guard layer.bounds.insetBy(dx: -spread, dy: -spread).intersects(visible) else {
          return false
        }
        // If we meet glass, the separate drawing passes below collect their own observations.
        var nested: [UIScrollView] = []
        var animated = false
        let clip = layer.clipped(visible)
        if canRenderTogether(model, in: clip, animated: &animated, scrolls: &nested) {
          scrolls.formUnion(nested)
          moving = moving || animated
          let picture = animated ? model.presentation() ?? layer : layer
          picture.render(in: context)
          return false
        }
      }
      if layer.masksToBounds, !layer.bounds.intersects(visible) { return false }
      if let effect, effect.effect != nil {
        context.setFillColor(effect.standIn.resolvedColor(with: effect.traitCollection).cgColor)
        context.addPath(effect.outline(layer))
        context.fillPath()
        let content = effect.contentView.layer
        return draw(content, shown(content), above: nil)
      }
    }
    if layer.masksToBounds {
      context.addPath((model.delegate as? UIVisualEffectView)?.outline(layer) ?? layer.outline)
      context.clip()
    }
    if let mask = layer.mask as? CAShapeLayer, let shape = mask.path {
      var place = CGAffineTransform(
        translationX: mask.frame.minX - mask.bounds.minX, y: mask.frame.minY - mask.bounds.minY)
      if let shape = shape.copy(using: &place) {
        context.addPath(shape)
        context.clip()
      }
    }
    if let color = layer.backgroundColor, color.alpha > 0 {
      context.setFillColor(color)
      context.addPath(layer.outline)
      context.fillPath()
    }
    var children = model.sublayers ?? []
    if children.contains(where: { $0.zPosition != 0 }) {
      children = children.enumerated().sorted {
        ($0.element.zPosition, $0.offset) < ($1.element.zPosition, $1.offset)
      }.map(\.element)
    }
    for child in children {
      if child === target { return true }
      let next = above.flatMap { path[$0 - 1] === child ? $0 - 1 : nil }
      if next == nil, child.isHidden { continue }
      let face = shown(child)
      let opacity = face.opacity
      if next == nil, opacity <= 0 { continue }
      context.saveGState()
      defer { context.restoreGState() }
      context.concatenate(face.place)
      let faded = next == nil && opacity < 1
      if faded {
        context.setAlpha(CGFloat(opacity))
        context.beginTransparencyLayer(auxiliaryInfo: nil)
      }
      defer { if faded { context.endTransparencyLayer() } }
      if draw(child, face, above: next) { return true }
    }
    return false
  }
}

extension UIVisualEffectView {
  /// The flat colour closest to the effect once it is blurred.
  fileprivate var standIn: UIColor {
    if #available(iOS 26, *), let tint = (effect as? UIGlassEffect)?.tintColor { return tint }
    return effect == nil ? .clear : .systemBackground.withAlphaComponent(0.5)
  }

  /// Glass has its corners in its configuration, not in its layer.
  fileprivate func outline(_ layer: CALayer) -> CGPath {
    guard #available(iOS 26, *), effect is UIGlassEffect else { return layer.outline }
    let bounds = layer.bounds
    let corners: [UIRectCorner] = [.topLeft, .topRight, .bottomRight, .bottomLeft]
    let radii = corners.map { effectiveRadius(corner: $0) }
    return roundedBoxPath(
      bounds.minX, bounds.minY, bounds.width, bounds.height, radii.map { ($0, $0) })
  }
}

extension CALayer {
  /// Only a background, a clip and children, all of which `Backdrop` draws itself.
  fileprivate var isPlain: Bool {
    contents == nil && borderWidth == 0 && shadowOpacity == 0 && type(of: self) == CALayer.self
      && (mask == nil || (mask as? CAShapeLayer)?.path != nil)
  }

  fileprivate var place: CGAffineTransform {
    CGAffineTransform(
      translationX: -bounds.minX - anchorPoint.x * bounds.width,
      y: -bounds.minY - anchorPoint.y * bounds.height
    ).concatenating(affineTransform())
      .concatenating(CGAffineTransform(translationX: position.x, y: position.y))
  }

  fileprivate func clipped(_ rect: CGRect) -> CGRect {
    let area = masksToBounds ? rect.intersection(bounds) : rect
    guard let mask = mask as? CAShapeLayer, let path = mask.path else { return area }
    return area.intersection(path.boundingBoxOfPath.applying(mask.place))
  }

  fileprivate var outline: CGPath {
    let radius = min(cornerRadius, bounds.width / 2, bounds.height / 2)
    guard radius > 0 else { return CGPath(rect: bounds, transform: nil) }
    return CGPath(roundedRect: bounds, cornerWidth: radius, cornerHeight: radius, transform: nil)
  }
}

/// A near-Gaussian blur whose sigma is constant along a row and falls linearly to zero at the last
/// one. Three box passes per axis read running sums, so the cost does not depend on the radius.
private struct RowBlur {
  private typealias Pixel = SIMD4<Float>
  private(set) var width = 0, height = 0
  private var sigma: Float = 0
  var fresh = true
  private var source: [UInt8] = [], blurred: [UInt8] = []
  private var pixels: [Pixel] = [], sums: [Pixel] = []
  private var reach: [Float] = [], alpha: [Float] = []
  private let space = CGColorSpace(name: CGColorSpace.sRGB)!
  private let format =
    CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue

  mutating func resize(_ width: Int, _ height: Int, sigma top: Float) {
    guard width != self.width || height != self.height || top != sigma else { return }
    (self.width, self.height, sigma) = (width, height, top)
    source = [UInt8](repeating: 0, count: width * height * 4)
    (blurred, fresh) = (source, true)
    pixels = Array(repeating: .zero, count: width * height)
    sums = Array(repeating: .zero, count: (height + 1) * width + 1)
    let last = Float(max(1, height - 1))
    let rows = (0..<height).map { top * (1 - Float($0) / last) }
    // Three boxes of half-width r have the variance ((2r + 1)^2 - 1) / 4.
    reach = rows.map { (($0 * $0 * 4 + 1).squareRoot() - 1) / 2 }
    // The sharp content itself shows where the blur is too small to see.
    alpha = rows.map {
      let t = min(1, $0 / min(1.5, top / 4))
      return t * t * (3 - 2 * t)
    }
  }

  mutating func capture(_ draw: (CGContext) -> Void) {
    source.withUnsafeMutableBytes { bytes in
      guard
        let context = CGContext(
          data: bytes.baseAddress, width: width, height: height, bitsPerComponent: 8,
          bytesPerRow: width * 4, space: space, bitmapInfo: format)
      else { return }
      context.clear(CGRect(x: 0, y: 0, width: width, height: height))
      context.translateBy(x: 0, y: CGFloat(height))
      context.scaleBy(x: 1, y: -1)
      context.interpolationQuality = .low
      draw(context)
    }
  }

  /// Nil when the captured pixels equal those of the last image.
  mutating func blurIfChanged() -> CGImage? {
    guard fresh || memcmp(source, blurred, source.count) != 0 else { return nil }
    fresh = false
    // The next capture overwrites the older buffer, so neither is ever copied.
    swap(&source, &blurred)
    let (width, height) = (width, height)
    var output = Data(count: width * height * 4)
    pixels.withUnsafeMutableBufferPointer { pixels in
      let pixels = pixels.baseAddress!
      for i in 0..<width * height {
        pixels[i] = Pixel(
          Float(blurred[i * 4]), Float(blurred[i * 4 + 1]), Float(blurred[i * 4 + 2]),
          Float(blurred[i * 4 + 3]))
      }
      sums.withUnsafeMutableBufferPointer { sums in
        let sums = sums.baseAddress!
        for _ in 0..<3 {
          for y in 0..<height {
            Self.box(pixels + y * width, count: width, reach: reach[y], sums)
          }
          for x in 0..<width { sums[x] = .zero }
          for i in 0..<width * height { sums[i + width] = sums[i] + pixels[i] }
          for y in 0..<height {
            let box = Box(y, height, reach[y])
            let (low, high) = (sums + box.low * width, sums + box.high * width)
            let (below, above) = (sums + box.below * width, sums + box.above * width)
            for x in 0..<width {
              let ends = (above[x] - high[x]) + (low[x] - below[x])
              pixels[y * width + x] = (high[x] - low[x] + ends * box.part) * box.weight
            }
          }
        }
      }
      output.withUnsafeMutableBytes { bytes in
        let output = bytes.bindMemory(to: SIMD4<UInt8>.self)
        for y in 0..<height {
          for i in y * width..<(y + 1) * width {
            output[i] = SIMD4(clamping: SIMD4<Int32>(pixels[i] * alpha[y] + 0.5))
          }
        }
      }
    }
    guard let provider = CGDataProvider(data: output as CFData) else { return nil }
    return CGImage(
      width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4,
      space: space, bitmapInfo: CGBitmapInfo(rawValue: format), provider: provider, decode: nil,
      shouldInterpolate: true, intent: .defaultIntent)
  }

  private static func box(
    _ row: UnsafeMutablePointer<Pixel>, count: Int, reach: Float,
    _ sums: UnsafeMutablePointer<Pixel>
  ) {
    sums[0] = .zero
    for x in 0..<count { sums[x + 1] = sums[x] + row[x] }
    for x in 0..<count {
      let box = Box(x, count, reach)
      let ends = (sums[box.above] - sums[box.high]) + (sums[box.low] - sums[box.below])
      row[x] = (sums[box.high] - sums[box.low] + ends * box.part) * box.weight
    }
  }

  /// The samples a box covers around `center`: whole ones in `low..<high`, and `part` of the next
  /// one at each end. Samples past an edge do not count, so an edge neither darkens nor clears.
  private struct Box {
    let low: Int, high: Int, below: Int, above: Int
    let part: Float, weight: Float

    @inline(__always) init(_ center: Int, _ count: Int, _ reach: Float) {
      let whole = Int(reach)
      part = reach - Float(whole)
      (low, high) = (max(0, center - whole), min(count, center + whole + 1))
      (below, above) = (max(0, low - 1), min(count, high + 1))
      weight = 1 / (Float(high - low) + part * Float((low - below) + (above - high)))
    }
  }
}
