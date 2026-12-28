import Foundation
import Metal
import QuartzCore

final class Snapshot {
  var row: ExactSceneLinearGradient?
  func row<T>(_: UInt32, _: SceneTable) -> T? { row as? T }
}

/// The colour CSS gives a point: `at` measures it along the gradient, from 0 to 1.
struct Layer {
  let from, to: [Double]
  let at: (Double, Double) -> Double

  func over(_ below: [Double], _ x: Double, _ y: Double) -> [Double] {
    let t = min(max(at(x, y), 0), 1)
    // Colours are premultiplied, so both stops share an opacity here.
    let color = zip(from, to).map { $0 + ($1 - $0) * t }
    return zip(color, below).map { $0 * color[3] + $1 * (1 - color[3]) }.dropLast() + [1]
  }
}

func rgba(_ n: UInt32) -> [Double] { [24, 16, 8, 0].map { Double(n >> $0 & 255) / 255 } }

func ramp(_ from: UInt32, _ to: UInt32) -> ExactSceneGradientRamp {
  var ramp = ExactSceneGradientRamp()
  ramp.count = 2
  ramp.stops.0 = ExactSceneGradientStop(at: 0, rgba: from)
  ramp.stops.1 = ExactSceneGradientStop(at: 1, rgba: to)
  return ramp
}

// `CALayer.render(in:)` changes a gradient's colours, so draw through Core Animation.
@MainActor final class Screen {
  let texture: MTLTexture
  let queue: MTLCommandQueue
  let renderer: CARenderer
  let root = CALayer()

  init(_ width: Int, _ height: Int) {
    let device = MTLCreateSystemDefaultDevice()!
    let shape = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .bgra8Unorm, width: width, height: height, mipmapped: false)
    shape.usage = [.renderTarget, .shaderRead, .shaderWrite]
    texture = device.makeTexture(descriptor: shape)!
    queue = device.makeCommandQueue()!
    renderer = CARenderer(
      mtlTexture: texture,
      options: [
        kCARendererMetalCommandQueue: queue,
        kCARendererColorSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
      ])
    root.frame = CGRect(x: 0, y: 0, width: width, height: height)
    root.backgroundColor = CGColor(srgbRed: 1, green: 1, blue: 1, alpha: 1)
    root.actions = ["sublayers": NSNull()]
    renderer.layer = root
    renderer.bounds = root.bounds
  }

  /// Rows of RGBA bytes from y = 0, with `layer` at the origin. The layer then leaves the tree,
  /// so a later change to it does not animate.
  func draw(_ layer: CALayer) -> [UInt8] {
    layer.frame.origin = .zero
    root.sublayers = [layer]
    defer {
      root.sublayers = nil
      CATransaction.flush()
    }
    CATransaction.flush()
    renderer.beginFrame(atTime: CACurrentMediaTime(), timeStamp: nil)
    renderer.addUpdate(root.bounds)
    renderer.render()
    renderer.endFrame()
    let fence = queue.makeCommandBuffer()!
    fence.commit()
    fence.waitUntilCompleted()
    let (w, h) = (texture.width, texture.height)
    var bytes = [UInt8](repeating: 0, count: w * h * 4)
    texture.getBytes(
      &bytes, bytesPerRow: w * 4, from: MTLRegionMake2D(0, 0, w, h), mipmapLevel: 0)
    for pixel in stride(from: 0, to: bytes.count, by: 4) { bytes.swapAt(pixel, pixel + 2) }
    return bytes
  }
}

/// Whether a pixel of the box differs from its CSS colour by more than 4 of 255. A pixel on a hard
/// edge has none.
func differs(
  _ image: [UInt8], _ w: Int, _ h: Int, _ color: (Double, Double) -> [Double]?
) -> Bool {
  for y in stride(from: 2, to: h, by: 5) {
    for x in stride(from: 14, to: w - 14, by: 7) {
      guard let want = color(Double(x) + 0.5, Double(y) + 0.5) else { continue }
      for channel in 0..<3 {
        let got = Double(image[(y * 160 + x) * 4 + channel])
        if abs(got - want[channel] * 255) > 4 { return true }
      }
    }
  }
  return false
}

@MainActor func run() -> [String] {
  var failures: [String] = []
  let screen = Screen(160, 60)
  let owner = CALayer()
  let view = NSObject()
  let snapshot = Snapshot()
  owner.cornerRadius = 12
  let (red, blue): (UInt32, UInt32) = (0xff00_0080, 0x0000_ff80)
  let (teal, sand): (UInt32, UInt32) = (0x14b8_a6ff, 0xffcf_a8ff)
  // A stripe above a circle that reaches the farthest corner, before and after a resize.
  for (w, h, dark) in [(100, 60, false), (160, 60, true)] {
    owner.bounds = CGRect(x: 0, y: 0, width: w, height: h)
    let (width, height) = (Double(w), Double(h))
    let radius = hypot(width * 0.75, height / 2)
    var row = ExactSceneLinearGradient()
    row.start_x = 0.25
    row.start_y = 0.5
    row.end_x = Float(0.25 + radius / width)
    row.end_y = Float(0.5 + radius / height)
    row.light = ramp(teal, sand)
    row.dark = ramp(sand, teal)
    row.radial = 1
    row.above_count = 1
    row.above.0 = ExactSceneGradientLayer(
      start_x: 0, start_y: 0.5, end_x: 1, end_y: 0.5, light: ramp(red, blue),
      dark: ramp(blue, red))
    snapshot.row = row
    NativeGradient.configure(view, snapshot, 1)
    NativeGradient.current(view)!.paint(owner, dark: dark)
    let circle = Layer(from: rgba(dark ? sand : teal), to: rgba(dark ? teal : sand)) {
      hypot($0 - width / 4, $1 - height / 2) / radius
    }
    let stripe = Layer(from: rgba(dark ? blue : red), to: rgba(dark ? red : blue)) { x, _ in
      x / width
    }
    let image = screen.draw(owner)
    let wrong = differs(image, w, h) { stripe.over(circle.over([1, 1, 1, 1], $0, $1), $0, $1) }
    if wrong { failures.append("\(w)x\(h) colours") }
    if image[0..<3] != [255, 255, 255] { failures.append("\(w)x\(h) corner") }
  }
  let bottom = owner.sublayers![0] as! CAGradientLayer
  // A mask on the bottom layer clips the layers above it.
  let shape = CAShapeLayer()
  shape.bounds = owner.bounds
  shape.path = CGPath(rect: CGRect(x: 0, y: 0, width: 80, height: 60), transform: nil)
  shape.fillColor = nil
  NativeGradient.current(view)!.paint(shape, dark: true)
  let masked = screen.draw(shape)
  if masked[(30 * 160 + 120) * 4..<(30 * 160 + 120) * 4 + 3] != [255, 255, 255] {
    failures.append("mask")
  }
  // One linear gradient at `45deg`, whose ends reach the corners of the box, then of the padding
  // box inside a border.
  for (name, inner) in [
    ("diagonal", CGRect(x: 0, y: 0, width: 160, height: 60)),
    ("border", CGRect(x: 40, y: 10, width: 100, height: 20)),
  ] {
    let reach = (inner.width + inner.height) / 4
    var row = ExactSceneLinearGradient()
    row.start_x = Float((inner.midX - reach) / 160)
    row.start_y = Float((inner.midY + reach) / 60)
    row.end_x = Float((inner.midX + reach) / 160)
    row.end_y = Float((inner.midY - reach) / 60)
    row.light = ramp(teal, sand)
    snapshot.row = row
    NativeGradient.configure(view, snapshot, 1)
    NativeGradient.current(view)!.paint(owner, dark: false)
    let diagonal = Layer(from: rgba(teal), to: rgba(sand)) {
      ($0 - inner.minX + inner.maxY - $1) / (inner.width + inner.height)
    }
    if differs(screen.draw(owner), 160, 60, { diagonal.over([1, 1, 1, 1], $0, $1) }) {
      failures.append(name)
    }
  }
  if owner.sublayers?.first !== bottom { failures.append("layer") }
  if bottom.type != .axial || bottom.sublayers?.isEmpty == false { failures.append("leftover") }
  // A count past the row's end paints the three it holds, and an added layer is left alone.
  var row = snapshot.row!
  row.above_count = 9
  snapshot.row = row
  NativeGradient.configure(view, snapshot, 1)
  NativeGradient.current(view)!.paint(owner, dark: true)
  if bottom.sublayers?.count != 3 { failures.append("count") }
  bottom.actions = ["sublayers": NSNull()]
  bottom.addSublayer(CAGradientLayer())
  NativeGradient.current(view)!.paint(owner, dark: true)
  return failures + turned(screen, owner, view, snapshot)
}

/// Conic and repeating layers, over a plain one, before and after a resize.
@MainActor func turned(
  _ screen: Screen, _ owner: CALayer, _ view: NSObject, _ snapshot: Snapshot
) -> [String] {
  var failures: [String] = []
  let (teal, sand): (UInt32, UInt32) = (0x14b8_a6ff, 0xffcf_a8ff)
  let (red, blue): (UInt32, UInt32) = (0xff00_0080, 0x0000_ff80)
  let colors = Layer(from: rgba(teal), to: rgba(sand)) { t, _ in t }
  for (w, h) in [(100, 60), (160, 60)] {
    owner.bounds = CGRect(x: 0, y: 0, width: w, height: h)
    let (width, height) = (Double(w), Double(h))
    /// Draws one layer between two points. `at` gives a pixel its place in the ramp from 0 to 1,
    /// and how many pixels away the ramp starts again.
    func check(
      _ name: String, _ start: (Double, Double), _ end: (Double, Double), conic: Bool,
      _ at: (Double, Double) -> (Double, edge: Double)
    ) {
      var row = ExactSceneLinearGradient()
      (row.start_x, row.start_y) = (Float(start.0 / width), Float(start.1 / height))
      (row.end_x, row.end_y) = (Float(end.0 / width), Float(end.1 / height))
      row.light = ramp(teal, sand)
      (row.conic, row.repeating) = conic ? (1, 0) : (0, 1)
      snapshot.row = row
      NativeGradient.configure(view, snapshot, 1)
      NativeGradient.current(view)!.paint(owner, dark: false)
      let image = screen.draw(owner)
      let wrong = differs(image, w, h) { x, y in
        let (t, edge) = at(x, y)
        return edge < 1.5 ? nil : colors.over([1, 1, 1, 1], t, 0)
      }
      if wrong { failures.append("\(w)x\(h) \(name)") }
      if image[0..<3] != [255, 255, 255] { failures.append("\(w)x\(h) \(name) corner") }
    }
    // `from 90deg at 25% 40px`: the turn starts to the right and runs clockwise.
    let centre = (width / 4, 40.0)
    check("conic", centre, (centre.0 + 50, centre.1), conic: true) { x, y in
      let (dx, dy) = (x - centre.0, y - centre.1)
      let turn = atan2(dy, dx) / (2 * .pi)
      return (turn < 0 ? turn + 1 : turn, dx > 0 ? abs(dy) : hypot(dx, dy))
    }
    // From 5px to 29px along the line, level and then at an angle.
    for (name, ux, uy) in [("repeats", 1.0, 0.0), ("diagonal repeats", 0.6, 0.8)] {
      check(name, (5 * ux, 5 * uy), (29 * ux, 29 * uy), conic: false) { x, y in
        let t = (x * ux + y * uy - 5) / 24
        let part = t - t.rounded(.down)
        return (part, min(part, 1 - part) * 24)
      }
    }
    check("short repeats", (0, 0), (0.02, 0), conic: false) { _, _ in (0.5, 24) }
  }
  // A repeating layer over a conic one. Then the same layers draw a plain gradient.
  var row = snapshot.row!
  (row.start_x, row.start_y, row.end_x, row.end_y) = (0.5, 0.5, 1, 0.5)
  (row.conic, row.repeating, row.above_count) = (1, 2, 1)
  row.above.0 = ExactSceneGradientLayer(
    start_x: 0, start_y: 0, end_x: 0.25, end_y: 0, light: ramp(red, blue), dark: ramp(red, blue))
  for plain in [false, true] {
    if plain {
      (row.start_x, row.conic, row.repeating, row.above_count) = (0, 0, 0, 0)
    }
    snapshot.row = row
    NativeGradient.configure(view, snapshot, 1)
    NativeGradient.current(view)!.paint(owner, dark: false)
    let stripe = Layer(from: rgba(red), to: rgba(blue)) { x, _ in x / 40 - (x / 40).rounded(.down) }
    let wrong = differs(screen.draw(owner), 160, 60) { x, y in
      if plain { return colors.over([1, 1, 1, 1], x / 160, 0) }
      let turn = atan2(y - 30, x - 80) / (2 * .pi)
      let edge = min(abs(x - (x / 40).rounded() * 40), x > 80 ? abs(y - 30) : 9)
      let below = colors.over([1, 1, 1, 1], turn < 0 ? turn + 1 : turn, 0)
      return edge < 1.5 ? nil : stripe.over(below, x, y)
    }
    if wrong { failures.append(plain ? "plain again" : "order") }
  }
  return failures
}

/// Inspect the image before the compositor resamples it.
@MainActor func retina() -> [String] {
  let owner = CALayer()
  owner.contentsScale = 3
  let view = NSObject()
  let snapshot = Snapshot()
  var row = ExactSceneLinearGradient()
  row.light = ramp(0xff00_00ff, 0x0000_ffff)
  row.repeating = 1
  row.stop_source.0 = 1
  var failures: [String] = []
  func paint(_ width: Int, _ offset: Int) -> CALayer {
    owner.bounds = CGRect(x: 0, y: 0, width: width, height: 40)
    row.start_x = Float(offset) / Float(width)
    row.end_x = Float(offset + 24) / Float(width)
    snapshot.row = row
    NativeGradient.configure(view, snapshot, 1)
    let fill = NativeGradient.current(view)!
    fill.paint(owner, dark: false)
    return gradientFace(fill.layer)!
  }
  // At the start of the first turn, the fractional part can round up to one.
  let face = paint(128, 10)
  let image = face.contents as! CGImage
  let data = image.dataProvider!.data! as Data
  let edge = Array(data.dropFirst(29 * 4).prefix(8))
  if edge != [2, 0, 253, 255, 253, 0, 2, 255] { failures.append("seam") }
  for (name, width, offset) in [("offset", 128, -20000), ("shrink", 4096, 0)] {
    row.stop_source.0 += 1
    _ = paint(width, offset)
    if offset != 0 { row.stop_source.0 += 1 }
    let small = paint(128, 0)
    let strip = small.contents as! CGImage
    if abs(CGFloat(strip.width) / small.bounds.width - 3) > 0.001 { failures.append(name) }
  }
  let clock = CABasicAnimation(keyPath: "bounds.size.width")
  (clock.beginTime, clock.duration) = (CACurrentMediaTime(), 60)
  let resize = GradientResize(clock: clock, holds: false)
  for conic in [false, true] {
    (row.conic, row.repeating) = conic ? (1, 0) : (0, 1)
    let first = paint(100, 20)
    if conic && (first.contentsScale != 3 || first.sublayers?.first?.contentsScale != 3) {
      failures.append("scale")
    }
    let layer = NativeGradient.current(view)!.layer
    var old = GradientDetail()
    old.read(layer, row, 0)
    row.stop_source.0 += 1
    let next = paint(200, 160)
    var new = GradientDetail()
    new.read(layer, row, 0)
    new.follow(layer, old, resize, true)
    if next.animation(forKey: "exact.position") != nil {
      failures.append(conic ? "centre" : "origin")
    }
  }
  return failures
}

print(MainActor.assumeIsolated { run() + retina() }.joined(separator: ", "))
