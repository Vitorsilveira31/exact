// Plays the steps of a chart through the host's own code. After each, the picture is that of the
// drawing without loops, a shape that stays keeps its layer, and only new values make outlines.
#if targetEnvironment(macCatalyst)
  import UIKit
#else
  import AppKit
#endif

let (width, height, scale) = (240, 180, 2)

func read(_ path: String) -> Data { try! Data(contentsOf: URL(fileURLWithPath: path)) }
func lines(_ path: String) -> [[String]] {
  String(decoding: read(path), as: UTF8.self).split(separator: "\n").map {
    $0.split(separator: " ", omittingEmptySubsequences: false).map(String.init)
  }
}

final class Snapshot {
  private(set) var order: [UInt32] = []
  private var parents: [UInt32: Int64] = [:]
  private var paints: [UInt32: ExactSceneVectorPaint] = [:]
  private(set) var texts: [UInt32: NSData] = [:]
  private var svg: UInt32 { order[0] }
  var raw: UnsafeMutableRawPointer { Unmanaged.passUnretained(self).toOpaque() }

  init(_ path: String) {
    for line in lines(path) {
      let id = UInt32(line[0])!
      var paint = ExactSceneVectorPaint()
      (paint.node, paint.site) = (id, UInt32(line[2])!)
      let whole = line[3..<12].map { UInt32($0)! }
      (paint.current, paint.light, paint.dark) = (whole[0], whole[1], whole[2])
      (paint.fill, paint.fill_light, paint.fill_dark) = (whole[3], whole[4], whole[5])
      (paint.stroke, paint.stroke_light, paint.stroke_dark) = (whole[6], whole[7], whole[8])
      (paint.radius, paint.stroke_width) = (Float(line[12])!, Float(line[13])!)
      (paint.stroke_opacity, paint.dash_offset) = (Float(line[14])!, Float(line[15])!)
      order.append(id)
      (parents[id], paints[id]) = (Int64(line[1])!, paint)
      var outline = Data()
      var at = line[16].startIndex
      while at < line[16].endIndex {
        let next = line[16].index(at, offsetBy: 2)
        outline.append(UInt8(line[16][at..<next], radix: 16)!)
        at = next
      }
      texts[id] = outline.base64EncodedData() as NSData
    }
  }

  func draws(_ id: UInt32, in record: VectorRecord) -> Bool {
    guard let template = record.parts[paints[id]!.site - paints[svg]!.site] else { return false }
    return record.nodes[template.nodes.lowerBound].shape != nil
  }

  func parent(_ id: UInt32) -> Int64 { parents[id] ?? -1 }
  func subtree(_ ids: [UInt32]) -> [UInt32] {
    precondition(ids == [svg])
    return order
  }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? { paints[id] as? T }
  func node(_ id: Int64) -> ExactSceneNode? {
    var node = ExactSceneNode()
    node.kind = id == Int64(svg) ? SceneKind.svg.rawValue : SceneKind.svgpart.rawValue
    return id < 0 || paints[UInt32(id)] == nil ? nil : node
  }
  func name(_ id: UInt32) -> String { "" }
  func isAccessibilityHidden(_ id: UInt32) -> Bool { false }
  /// Whether a shape that both scenes have gets another outline.
  func reshapes(_ id: UInt32, since old: Snapshot) -> Bool {
    texts[id] != old.texts[id] || paints[id]!.radius != old.paints[id]!.radius
  }
}

struct Revision {
  var nodes: [ExactSceneNode] = []
  var vectors: [ExactSceneVectorPaint] = []

  init(_ path: String) {
    for line in lines(path) {
      if line.count == 2 {
        var node = ExactSceneNode()
        node.node = UInt32(line[0])!
        node.kind = (line[1] == "part=true" ? SceneKind.svgpart : .box).rawValue
        nodes.append(node)
      } else {
        var paint = ExactSceneVectorPaint()
        paint.node = UInt32(line[0])!
        vectors.append(paint)
      }
    }
  }
}

func exact_snapshot_side_text(
  _ raw: UnsafeMutableRawPointer?, _ table: UInt32, _ key: UInt64,
  _ count: UnsafeMutablePointer<Int>
) -> UnsafePointer<UInt8>? {
  let text = Unmanaged<Snapshot>.fromOpaque(raw!).takeUnretainedValue().texts[UInt32(key)]!
  count.pointee = text.length
  return text.length == 0 ? nil : text.bytes.assumingMemoryBound(to: UInt8.self)
}

func stringBytes(_ fetch: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
  var count = 0
  guard let bytes = fetch(&count) else { return "" }
  return String(decoding: UnsafeBufferPointer(start: bytes, count: count), as: UTF8.self)
}

#if targetEnvironment(macCatalyst)
  final class SessionView: UIView {
    var snapshot: Snapshot?
    var views: [UInt32: UIView] = [:]
    var vectorCatalogue: VectorCatalogue?
  }

  @MainActor final class Host {
    let session = SessionView()
    let view = SceneVectorView(frame: CGRect(x: 0, y: 0, width: width, height: height))
    init(_ data: Data) { session.vectorCatalogue = try! VectorCatalogue(data) }

    func show(_ scene: Snapshot, _ revision: Revision) -> CALayer {
      (session.snapshot, session.views) = (scene, [scene.order[0]: view])
      let parts = revision.nodes.filter { $0.kind == SceneKind.svgpart.rawValue }.map { $0.node }
      let changed = session.vectorRoots(revision.vectors.map { $0.node } + parts)
      if !changed.union(revision.nodes.map { $0.node }).isDisjoint(with: scene.order.prefix(1)) {
        session.vectorFace(scene.order[0])
      }
      view.layoutIfNeeded()
      view.vector!.layoutIfNeeded()
      return view.vector!.layer
    }
  }

  @MainActor func still(_ data: Data) -> CALayer {
    let view = VectorView(record: try! VectorRecord.decode(data, at: 12).0)
    view.frame = CGRect(x: 0, y: 0, width: width, height: height)
    view.layoutIfNeeded()
    return view.layer
  }
#else
  final class SessionView: NSView { var vectorStoreStorage: AnyObject? }
  var catalogue = Data()
  func macVectorData() -> Data { catalogue }

  @MainActor final class Host {
    let session = SessionView()
    let view = SceneVectorView(frame: CGRect(x: 0, y: 0, width: width, height: height))
    init(_ data: Data) { catalogue = data }

    func show(_ scene: Snapshot, _ revision: Revision) -> CALayer {
      var changed = Set(revision.nodes.map { $0.node })
      addVectorTouched(&changed, revision, scene)
      if changed.contains(scene.order[0]) {
        precondition(configureMacVectorView(view, scene.order[0], scene, session, nil))
      }
      if scene.order.count == 1 {
        // A hidden view drops its layers and makes them again from the copies.
        view.clearDisplay()
        view.drawLayers()
      }
      return view.layer!.sublayers![0]
    }
  }

  @MainActor func still(_ data: Data) -> CALayer {
    let view = SceneVectorView(frame: CGRect(x: 0, y: 0, width: width, height: height))
    let site = data.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: 4, as: UInt32.self) }
    view.configure(
      site: site, store: MacVectorStore(data: data), currentLight: 0xff, currentDark: 0xff,
      hasCurrent: true, label: ""
    ) { _, _, _ in nil }
    view.drawLayers()
    return view.layer!.sublayers![0]
  }
#endif

func shapes(_ layer: CALayer) -> [CAShapeLayer] {
  (layer.sublayers ?? []).flatMap { ($0 as? CAShapeLayer).map { [$0] } ?? shapes($0) }
}

@MainActor func play(_ name: String, steps: Int, on screen: Screen) -> [String] {
  let host = Host(read(name))
  let record = try! VectorRecord.decode(read(name), at: 12).0
  var wrong: [String] = []
  // The old layers stay alive, so that no new one gets the address of one of them.
  var before: (scene: Snapshot, layers: [CAShapeLayer], outlines: [ObjectIdentifier: CGPath])?
  for step in 0..<steps {
    let scene = Snapshot("\(name)-scene\(step)")
    let start = CACurrentMediaTime()
    let drawing = host.show(scene, Revision("\(name)-changes\(step)"))
    let time = CACurrentMediaTime() - start
    let layers = shapes(drawing)
    let outlines = Dictionary(
      uniqueKeysWithValues: layers.map { (ObjectIdentifier($0), $0.path!) })
    if let before {
      let (old, new) = (Set(before.scene.order), Set(scene.order))
      let changed = new.intersection(old).filter { scene.reshapes($0, since: before.scene) }
      let kept = outlines.filter { before.outlines[$0.key] != nil }
      let reshaped = kept.filter { before.outlines[$0.key]! !== $0.value }
      // Definitions and groups have scene nodes too, but no shape layer.
      let shapes = new.subtracting(old).filter { scene.draws($0, in: record) }
      if outlines.count - kept.count != shapes.count { wrong.append("\(name) \(step) new layers") }
      if reshaped.count != changed.count { wrong.append("\(name) \(step) new outlines") }
      if name == "wide" && step == 1 {
        precondition(changed.count == 1)
        print("one of ten outlines of 500 points changed in", time * 1000, "ms")
      }
    }
    if screen.pixels(drawing) != screen.pixels(still(read("\(name)-still\(step)"))) {
      wrong.append("\(name) \(step) pixels")
    }
    before = (scene, layers, outlines)
  }
  return wrong
}

@main struct Loops {
  @MainActor static func main() {
    let screen = Screen(width: width, height: height, scale: scale)
    // The first render of nested masks changes antialiasing by one channel
    // level. Prime the renderer with the reference before drawing any live frame.
    _ = screen.pixels(still(read("chart-still0")))
    let wrong = play("chart", steps: 11, on: screen) + play("wide", steps: 4, on: screen)
    print(wrong.isEmpty ? "every step matches" : wrong.joined(separator: "; "))
    exit(wrong.isEmpty ? 0 : 1)
  }
}
