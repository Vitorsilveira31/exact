import UIKit

enum SceneTable: UInt32 { case pointertarget, transform, effect }
struct SceneRevision {
  struct Row { var node: UInt32 }
  struct Removal { var table: UInt32, key: UInt64 }
  var pointer_targets: [Row] = []
  var effects: [Row] = []
  var removals: [Removal] = []
}
struct ExactScenePointerTarget { var down = 1, motion = 1, up = 1 }
struct ExactSceneEffect { var interactive = 1 }
struct ExactSceneTransform { var touch_action = 0 }
struct NativeTarget {}
enum SceneNativeEvent { case pointerdown, pointerup, pointermove, pointercancel }
final class Snapshot {
  var pointer = ExactScenePointerTarget()
  var effect = ExactSceneEffect()
  func nativeTarget(_ id: UInt32) -> NativeTarget? { NativeTarget() }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    switch table {
    case .pointertarget: return pointer as? T
    case .effect: return effect as? T
    case .transform: return ExactSceneTransform() as? T
    }
  }
}
class SessionView: UIView {
  var events: [SceneNativeEvent] = []
  var interruptOnMove = false
  var payloads: [String] = []
  var snapshot: Snapshot? = Snapshot()
  func nativeInput(_ target: NativeTarget, _ event: SceneNativeEvent, value: String) {
    events.append(event)
    payloads.append(value)
    if interruptOnMove && event == .pointermove { interruptPointer(self) }
  }
}
class Finger: UITouch {
  var hit: UIView!
  var point = CGPoint.zero
  var time = 0.0
  override var timestamp: TimeInterval { time }
  override func preciseLocation(in view: UIView?) -> CGPoint { point }
  override var view: UIView? { hit }
  override func location(in view: UIView?) -> CGPoint { .zero }
}
class History: UIEvent {
  var points: [UITouch] = []
  override func coalescedTouches(for touch: UITouch) -> [UITouch]? { points }
}
@main struct Probe {
  @MainActor static func main() {
    let host = SessionView()
    let scroll = UIScrollView()
    let view = UILabel()
    host.addSubview(scroll)
    scroll.addSubview(view)
    let snapshot = host.snapshot!
    func bind(_ id: UInt32) -> UIGestureRecognizer {
      applyPointer(host, snapshot, view, id, true)
      return view.gestureRecognizers!.first!
    }
    let event = History()
    let touch = Finger()
    touch.hit = view
    let original = bind(1)
    // Two moves arrive before the display link fires. The second has no history.
    let corner = Finger()
    corner.point = CGPoint(x: 0, y: 30)
    corner.time = 0.001
    original.touchesBegan([touch], with: event)
    touch.point = CGPoint(x: 20, y: 30)
    touch.time = 0.002
    event.points = [corner, touch]
    original.touchesMoved([touch], with: event)
    touch.point.x = 50
    touch.time = 0.003
    event.points = []
    original.touchesMoved([touch], with: event)
    original.touchesEnded([touch], with: event)
    precondition(host.events == [.pointerdown, .pointermove, .pointerup])
    let batch = host.payloads[1].split(separator: ";").dropFirst().map { point in
      point.split(separator: ",").compactMap { Double($0) }
    }
    precondition(batch == [[0, 30, 1], [20, 30, 2], [50, 30, 3]], "lost or repeated a sample")

    // The 65th point flushes the first batch before the display link can run.
    for interrupt in [false, true] {
      event.points = (1...65).map { x in
        let point = Finger()
        point.point.x = CGFloat(x)
        point.time = touch.time + Double(x) / 1000
        return point
      }
      original.reset()
      host.events = []
      host.payloads = []
      host.interruptOnMove = interrupt
      original.touchesBegan([touch], with: event)
      touch.point.x = 65
      touch.time = event.points.last!.timestamp
      original.touchesMoved([touch], with: event)
      precondition(
        host.events.starts(with: [.pointerdown, .pointermove]), "full batch did not flush")
      precondition(host.payloads[1].split(separator: ";").count == 65)
      original.touchesEnded([touch], with: event)
      if interrupt {
        precondition(host.events == [.pointerdown, .pointermove, .pointercancel])
      } else {
        precondition(host.events == [.pointerdown, .pointermove, .pointermove, .pointerup])
        let positions = host.payloads[1...2].flatMap { payload in
          payload.split(separator: ";").dropFirst().map { Double($0.prefix { $0 != "," })! }
        }
        precondition(positions == (1...65).map(Double.init))
      }
    }
    host.interruptOnMove = false
    event.points = []
    original.reset()
    host.events = []
    original.touchesBegan([touch], with: event)
    precondition(host.payloads.last!.split(separator: ";").count == 2, "cancel leaked a point")
    original.touchesMoved([touch], with: event)
    resetLinkedView(host, 1, view)
    precondition(host.events == [.pointerdown, .pointercancel])
    precondition(!host.payloads.last!.contains(";"), "cancel kept the unfinished stroke")
    precondition(!hasPointer(view) && original.view == nil, "pooled row still tracks its touch")
    let reused = bind(2)
    snapshot.pointer.down = 0
    var gates = Set<UInt32>()
    let revision = SceneRevision(pointer_targets: [.init(node: 2)])
    host.pointerGates(revision, snapshot, &gates)
    precondition(gates == [2] && bind(2) === reused)
    host.events = []
    reused.touchesBegan([touch], with: event)
    reused.touchesEnded([touch], with: event)
    precondition(host.events == [.pointerup], "reused row kept its old handlers or contact")
    retireLinkedView(host, 2, view, departing: false, held: false)
    precondition(!hasPointer(view))
    let active = bind(3)
    active.touchesBegan([touch], with: event)
    NotificationCenter.default.post(name: UIApplication.willResignActiveNotification, object: nil)
    NotificationCenter.default.post(name: UIApplication.didBecomeActiveNotification, object: nil)
    precondition(host.events == [.pointerup, .pointercancel])
    snapshot.effect.interactive = 0
    view.isUserInteractionEnabled = false
    applyPointer(host, snapshot, view, 3, true)
    precondition(!view.isUserInteractionEnabled && !hasPointer(view))
  }
}
