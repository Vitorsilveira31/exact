let macGroupedLineInset: CGFloat = 10

struct ExactSceneSite {
  var node: UInt32 = 0
  var grouped_edges: UInt32
}

enum SceneTable { case site }
enum MacBoxBorder {
  static func suppress(_ layer: CALayer) {}
  static func paintUniform(
    _ target: CALayer, radius: CGFloat, width: CGFloat, border: CGColor
  ) {
    (target.cornerRadius, target.borderWidth, target.borderColor) = (radius, width, border)
  }
}

@MainActor final class BorderSetting: NSObject {
  static let shared = BorderSetting()
  var on = false
  let observers = NSHashTable<BorderObserver>.weakObjects()
  func set(_ next: Bool) {
    on = next
    autoreleasepool {
      for observer in observers.allObjects { observer.changed() }
    }
  }
}
final class BorderObserver: NSObject {
  let changed: @MainActor () -> Void
  init(_ changed: @escaping @MainActor () -> Void) { self.changed = changed }
}
@MainActor func macShowsBorders() -> Bool { BorderSetting.shared.on }
@MainActor func observeMacBorders(_ changed: @escaping @MainActor () -> Void) -> NSObject? {
  let observer = BorderObserver(changed)
  BorderSetting.shared.observers.add(observer)
  return observer
}

func packedNSColor(_ value: UInt32) -> NSColor {
  switch value {
  case 0x0000_000c: return .black
  case 0xffff_ff0c: return .white
  case 0x0000_0080: return .darkGray
  case 0xffff_ff8c: return .lightGray
  default: fatalError("unexpected separator colour")
  }
}

struct PixelGrid {
  let scale: CGFloat
  func snap(_ y: CGFloat) -> CGFloat { floor(y * scale + 0.5) / scale }
}

final class SceneBoxView: NSView {
  var groupedLines = MacGroupedLines()
  var requests = 0
  override var needsDisplay: Bool {
    get { requests > 0 }
    set { requests = newValue ? requests + 1 : 0 }
  }
}

@MainActor final class SessionView {
  var views: [UInt32: NSView] = [:]
  func placement(_ id: UInt32, in snapshot: Snapshot) -> (NSView, CGRect, CGPoint, PixelGrid) {
    (views[id]!, .zero, CGPoint(x: 20, y: 46.25), PixelGrid(scale: 2))
  }
}

enum SceneFlag { static let layoutRtl: UInt32 = 1 }
enum SceneKind: UInt32 { case box, text }
struct ExactSceneNode {
  let frame: CGRect
  var kind = SceneKind.box.rawValue
  var flags: UInt32 = 0
}

final class Snapshot {
  var children: [UInt32] = [2, 3, 4, 5]
  var policies: [UInt32: UInt32] = [2: 1, 3: 1, 4: 1, 5: 1]
  var hidden: UInt32?
  /// The artwork and the title of row 2.
  var parts: [UInt32: ExactSceneNode] = [:]
  func children(_ id: UInt32) -> [UInt32] {
    if parts[22] != nil {
      if id == 2 { return [20, 22] }
      if id == 20 { return [21] }
    }
    return id == 1 ? children : id == 2 ? parts.keys.sorted() : []
  }
  func firstChild(_ id: UInt32) -> UInt32? { children(id).first }
  func parent(_ id: UInt32) -> Int64 { id == 1 ? -1 : parts[id] == nil ? 1 : 2 }
  func hiddenByAuthor(_ id: UInt32) -> Bool { hidden == id }
  func row(_ id: UInt32, _ table: SceneTable) -> ExactSceneSite? {
    policies[id].map { ExactSceneSite(node: id, grouped_edges: $0) }
  }
  func node(_ id: UInt32) -> ExactSceneNode? {
    guard let i = children.firstIndex(of: id) else { return parts[id] }
    return ExactSceneNode(frame: CGRect(x: 0, y: 65 * i, width: 370, height: 64))
  }
}

MainActor.assumeIsolated {
  let scene = Snapshot()
  let host = SessionView()
  let card = SceneBoxView(frame: CGRect(x: 0, y: 0, width: 370, height: 259))
  host.views[1] = card
  let layer = CALayer()
  layer.bounds = card.bounds
  @MainActor func paint(_ ids: [UInt32], _ dark: Bool, sites: [UInt32] = []) {
    applyMacGroupedLines(host, scene, ids, sites.map { scene.row($0, .site)! })
    card.groupedLines.paint(layer, nil, dark)
  }
  paint([1, 2, 3, 4, 5], false)
  let lines = card.groupedLines.shape!
  precondition(lines.fillColor == NSColor.black.cgColor)
  @MainActor func check(_ expected: [Int]) {
    guard let path = lines.path else { fatalError("missing separator path") }
    precondition(layer.sublayers?.count == 1 && card.groupedLines.shape === lines)
    for y in 0..<259 {
      for x in 0..<370 {
        let inside = x >= 10 && x < 360 && expected.contains(y)
        precondition(path.contains(CGPoint(x: CGFloat(x) + 0.5, y: CGFloat(y) + 0.5)) == inside)
      }
    }
  }
  check([64, 129, 194])
  scene.policies[3] = 7
  paint([3], true)
  check([194])
  precondition(lines.fillColor == NSColor.white.cgColor)
  scene.children = [3, 2, 4, 5]
  paint([1], true)
  check([129, 194])
  scene.hidden = 4
  paint([4], true)
  check([129])
  // The line under row 2 starts at its marked title.
  scene.hidden = nil
  scene.children = [2, 4]
  scene.policies[21] = 1 << 31
  for rtl in [false, true] {
    for artwork: CGFloat in [24, 40] {
      let start = 10 + artwork + 8
      scene.parts[20] = ExactSceneNode(
        frame: CGRect(x: rtl ? 360 - artwork : 10, y: 8, width: artwork, height: 40))
      scene.parts[21] = ExactSceneNode(
        frame: CGRect(x: rtl ? 10 : start, y: 20, width: 360 - start, height: 16),
        kind: SceneKind.text.rawValue, flags: rtl ? SceneFlag.layoutRtl : 0)
      // A revision names the boxes that changed. The row keeps its size and is not among them.
      paint([20, 21], true)
      precondition(
        lines.path!.boundingBox
          == CGRect(x: rtl ? 10 : start, y: 64, width: 360 - start, height: 1))
    }
  }
  // The shared separator follows the title until the value moves below its label.
  scene.policies[22] = 1 << 31
  scene.parts[20] = ExactSceneNode(frame: CGRect(x: 10, y: 0, width: 190, height: 32))
  scene.parts[21] = ExactSceneNode(frame: CGRect(x: 40, y: 0, width: 150, height: 32))
  for (x, y, lead) in [(200, 0, 50), (10, 32, 10)] {
    scene.parts[22] = ExactSceneNode(frame: CGRect(x: x, y: y, width: 90, height: 32))
    paint([22], true)
    precondition(lines.path!.boundingBox.minX == CGFloat(lead))
  }
  scene.parts[22] = nil
  // A border that only hides a line names its row in the site records and nowhere else.
  for (policy, shown) in [(UInt32(5), false), (1, true)] {
    scene.policies[2] = policy
    paint([], true, sites: [2])
    precondition((card.groupedLines.shape != nil) == shown)
  }
  scene.parts = [:]
  scene.children = [2]
  paint([1], false)
  precondition(card.groupedLines.shape == nil && lines.superlayer == nil)

  // Show Borders gives the card of one row an edge. Nothing else about the card changes.
  let setting = BorderSetting.shared
  let frames = scene.children.map { scene.node($0)!.frame }
  @MainActor func turn(_ on: Bool, _ dark: Bool) {
    card.needsDisplay = false
    setting.set(on)
    precondition(card.needsDisplay, "the card must paint again")
    card.groupedLines.paint(layer, nil, dark)
    precondition(scene.children.map { scene.node($0)!.frame } == frames)
  }
  precondition(card.groupedLines.outline == nil && !card.groupedLines.active)
  layer.cornerRadius = 12
  layer.backgroundColor = NSColor.white.cgColor
  turn(true, false)
  let edge = card.groupedLines.outline!
  precondition(card.groupedLines.active && card.groupedLines.shape == nil)
  precondition(edge.superlayer === layer && edge.frame == layer.bounds && edge.fillColor == nil)
  precondition(edge.borderWidth == 1 && edge.cornerRadius == 12 && edge.path == nil)
  precondition(edge.borderColor == NSColor.darkGray.cgColor)
  let row = CALayer()
  layer.addSublayer(row)
  card.groupedLines.paint(layer, nil, false)
  precondition(
    edge.zPosition > 0 && layer.sublayers?.last === edge && !edge.isHidden,
    "an opaque row must not cover the edge")
  row.removeFromSuperlayer()
  layer.backgroundColor = nil
  card.groupedLines.paint(layer, nil, false)
  precondition(edge.isHidden, "a section without a card has no edge")
  layer.backgroundColor = NSColor.white.cgColor
  card.groupedLines.paint(layer, nil, true)
  precondition(edge.borderColor == NSColor.lightGray.cgColor)
  turn(false, false)
  precondition(card.groupedLines.outline == nil && layer.sublayers == nil)

  // With several rows the separators keep their path and their number.
  scene.hidden = nil
  scene.children = [2, 3, 4, 5]
  scene.policies[3] = 1
  paint([1], false)
  let separators = card.groupedLines.shape!
  let path = separators.path!
  setting.set(true)
  card.groupedLines.paint(layer, nil, false)
  precondition(card.groupedLines.shape === separators && separators.path == path)
  precondition(layer.sublayers?.count == 2)
  // A card with uneven corners is a path, and its edge follows it.
  let fill = CAShapeLayer()
  fill.path = CGPath(ellipseIn: layer.bounds, transform: nil)
  card.groupedLines.paint(layer, fill, false)
  precondition(card.groupedLines.outline?.path == fill.path)
  precondition(card.groupedLines.outline?.borderWidth == 0)
  precondition(card.groupedLines.outline?.isHidden == false)
  setting.set(false)
  precondition(layer.sublayers == [separators] && separators.path == path)

  // A card opened under the setting has its edge at once. Without grouped rows it has none.
  setting.on = true
  paint([1], false)
  precondition(card.groupedLines.outline != nil)
  let late = autoreleasepool { setting.observers.allObjects.first!.changed }
  scene.children = [2, 4]
  scene.policies = [:]
  paint([1, 2, 4], false)
  precondition(card.groupedLines.shape == nil && !card.groupedLines.active)
  precondition(layer.sublayers == nil && setting.observers.allObjects.isEmpty)
  late()
  precondition(!card.groupedLines.active, "a change under way reached a card without lines")
}
