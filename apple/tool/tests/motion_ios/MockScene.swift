enum SceneTable: UInt32 {
  case paint = 1
  case effect = 2
  case transform = 3
  case pressfeedback = 4
  case keyframeanim = 5
  case gesture = 6
  case scrolledge = 7
}

enum SceneFlag { static let pressable: UInt32 = 1 }

struct ExactSceneNode {
  var flags: UInt32 = 0
  var node: UInt32
  var generation: UInt32
  var x: Float = 0
  var y: Float = 0
  var width: Float
  var height: Float
}

struct ExactScenePaint {
  var node: UInt32 = 0
  var background_light: UInt32 = 0
  var background_dark: UInt32 = 0
  var top: Float = 0
  var top_light: UInt32 = 0
  var top_dark: UInt32 = 0
  var right: Float = 0
  var right_light: UInt32 = 0
  var right_dark: UInt32 = 0
  var bottom: Float = 0
  var bottom_light: UInt32 = 0
  var bottom_dark: UInt32 = 0
  var left: Float = 0
  var left_light: UInt32 = 0
  var left_dark: UInt32 = 0
}

struct ExactSceneScrollEdge {
  var effect: UInt32 = 0
  var soft: UInt32 = 0
  var hard: UInt32 = 0
  var hidden: UInt32 = 0
}

struct ExactSceneEffect {
  var node: UInt32
  var opacity: Float
}

struct ExactSceneTransform {
  var node: UInt32
  var tx: Float
  var ty: Float
  var tx_pct: Float
  var ty_pct: Float
  var tz: Float
  var scale: Float = 1
  var scale_y: Float = 1
  var angle: Float = 0
  var axis_x: Float = 0
  var axis_y: Float = 0
  var axis_z: Float = 1
}

struct ExactSceneGesture {
  var target_depth: UInt32 = 0
  var tx: Float = 0
  var ty: Float = 0
  var scale: Float = 1
  var rotate: Float = 0
}

struct ExactScenePressFeedback {
  var node: UInt32
  var opacity: Float
  var scale: Float
  var bg_light: UInt32
  var bg_dark: UInt32
  var flags: UInt32
}

struct ExactSceneKeyframeAnim {
  var node: UInt32
  var flags: UInt32
}

struct ExactSceneRemoval {
  var key: UInt64
  var table: UInt32
}

protocol SceneRevision {
  var transforms: [ExactSceneTransform] { get }
  var removals: [ExactSceneRemoval] { get }
}

struct MockRevision: SceneRevision {
  var transforms: [ExactSceneTransform] = []
  var removals: [ExactSceneRemoval] = []
}

func suppressLayerActions(_ layer: CALayer) {
  layer.actions = [
    "position": NSNull(),
    "bounds": NSNull(),
    "transform": NSNull(),
    "backgroundColor": NSNull(),
    "opacity": NSNull(),
  ]
}

func stringBytes(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
  var count = 0
  guard let ptr = read(&count), count > 0 else { return "" }
  return String(decoding: UnsafeBufferPointer(start: ptr, count: count), as: UTF8.self)
}

@MainActor
final class Snapshot {
  var nodes: [UInt32: ExactSceneNode] = [:]
  var parents: [UInt32: Int64] = [:]
  var paints: [UInt32: ExactScenePaint] = [:]
  var effects: [UInt32: ExactSceneEffect] = [:]
  var transforms: [UInt32: ExactSceneTransform] = [:]
  var edges: [UInt32: ExactSceneScrollEdge] = [:]
  var gestures: [UInt32: ExactSceneGesture] = [:]
  var pressFeedback: [UInt32: ExactScenePressFeedback] = [:]
  var keyframeAnims: [UInt32: ExactSceneKeyframeAnim] = [:]
  var keyframeWires: [UInt32: [UInt8]] = [:]

  var raw: UnsafeRawPointer {
    UnsafeRawPointer(Unmanaged.passUnretained(self).toOpaque())
  }

  func node(_ id: UInt32) -> ExactSceneNode? { nodes[id] }
  func parent(_ id: UInt32) -> Int64 { parents[id] ?? -1 }

  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    switch table {
    case .paint: return paints[id] as? T
    case .effect: return effects[id] as? T
    case .transform: return transforms[id] as? T
    case .scrolledge: return edges[id] as? T
    case .gesture: return gestures[id] as? T
    case .pressfeedback: return pressFeedback[id] as? T
    case .keyframeanim: return keyframeAnims[id] as? T
    }
  }
}

@MainActor
func exact_snapshot_side_text(
  _ raw: UnsafeRawPointer?, _ table: UInt32, _ node: UInt64, _ count: UnsafeMutablePointer<Int>?
) -> UnsafePointer<UInt8>? {
  guard let raw, table == SceneTable.keyframeanim.rawValue else {
    count?.pointee = 0
    return nil
  }
  let snap = Unmanaged<Snapshot>.fromOpaque(raw).takeUnretainedValue()
  guard let bytes = snap.keyframeWires[UInt32(node)], !bytes.isEmpty else {
    count?.pointee = 0
    return nil
  }
  count?.pointee = bytes.count
  return bytes.withUnsafeBufferPointer { $0.baseAddress }
}

// A detached page can queue property animations outside the layer's live
// animation dictionary. Only the last submission for each key will replay.
final class DeferredLayer: CALayer {
  var queued: [String: CAPropertyAnimation] = [:]
  override func add(_ animation: CAAnimation, forKey key: String?) {
    if let key, key.hasPrefix("exact.keyframe."), let track = animation as? CAPropertyAnimation {
      queued[key] = track
      if track is CABasicAnimation { super.add(animation, forKey: key) }
    } else {
      super.add(animation, forKey: key)
    }
  }
}

final class DeferredView: UIView {
  override class var layerClass: AnyClass { DeferredLayer.self }
}

func reorderCredit(_: SessionView, _: UInt32) -> UIEdgeInsets { .zero }

@MainActor func scrollsLeft(_ host: SessionView, _ id: UInt32) -> Bool { host.leftward == id }

@MainActor
final class SessionView: UIView, UIScrollViewDelegate {
  func scrollViewDidScroll(_ scroll: UIScrollView) {
    scrollTimelineMotionHook(self, UInt32(clamping: scroll.tag), scroll)
  }
  var snapshot: Snapshot?
  var leftward: UInt32?
  var views: [UInt32: UIView] = [:]
  var layers: [UInt32: CALayer] = [:]
  var paintCache: [ObjectIdentifier: (ExactScenePaint, CGSize, Int)] = [:]
  var departingLayers: Set<CALayer> = []
  var shadowTransforms: [UInt32: CATransform3D] = [:]
  var outerShadows: [UInt32: [CALayer]] = [:]
  fileprivate var gesture: GestureProbe?
  var activateCount = 0

  @objc func onActivate(_ sender: UIControl) {
    activateCount += 1
  }
}
