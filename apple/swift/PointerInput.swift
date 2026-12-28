import UIKit

@MainActor private final class PointerSequence: NSObject {
  weak var active: PointerInput?
  var id: UInt32 = 0

  override init() {
    super.init()
    NotificationCenter.default.addObserver(
      self, selector: #selector(interrupt), name: UIApplication.willResignActiveNotification,
      object: nil)
  }

  @objc func interrupt() { active?.cancel() }
  deinit { NotificationCenter.default.removeObserver(self) }
}

@MainActor private let pointerKey = unsafeBitCast(PointerSequence.self, to: UnsafeRawPointer.self)

@MainActor func interruptPointer(_ host: SessionView) {
  (objc_getAssociatedObject(host, pointerKey) as? PointerSequence)?.interrupt()
}

@MainActor private func pointerInput(_ view: UIView) -> PointerInput? {
  view.gestureRecognizers?.first { $0 is PointerInput } as? PointerInput
}

@MainActor func hasPointer(_ view: UIView) -> Bool { pointerInput(view) != nil }

@MainActor func pointerView(_ snapshot: Snapshot, _ id: UInt32) -> Bool {
  (snapshot.row(id, .pointertarget) as ExactScenePointerTarget?) != nil
}

@MainActor func detachPointer(_ view: UIView) {
  guard let input = pointerInput(view) else { return }
  input.cancel()
  view.removeGestureRecognizer(input)
}

extension SessionView {
  func pointerGates(_ revision: SceneRevision, _ snapshot: Snapshot, _ gates: inout Set<UInt32>) {
    for row in revision.pointer_targets { gates.insert(row.node) }
    for row in revision.effects where pointerView(snapshot, row.node) { gates.insert(row.node) }
    for removal in revision.removals
    where removal.table == SceneTable.pointertarget.rawValue
      || removal.table == SceneTable.effect.rawValue
    {
      gates.insert(UInt32(truncatingIfNeeded: removal.key))
    }
  }
}

@MainActor func applyPointer(
  _ host: SessionView, _ snapshot: Snapshot, _ view: UIView, _ id: UInt32, _ enabled: Bool
) {
  guard enabled, let row: ExactScenePointerTarget = snapshot.row(id, .pointertarget),
    (snapshot.row(id, .effect) as ExactSceneEffect?)?.interactive != 0
  else {
    detachPointer(view)
    return
  }
  if let input = pointerInput(view) {
    if input.node == id {
      input.row = row
      return
    }
    detachPointer(view)
  }
  let sequence: PointerSequence
  if let existing = objc_getAssociatedObject(host, pointerKey) as? PointerSequence {
    sequence = existing
  } else {
    sequence = PointerSequence()
    objc_setAssociatedObject(host, pointerKey, sequence, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
  view.addGestureRecognizer(PointerInput(host, sequence, id, row))
}

/// Observe the control's own tracking. When a scroll wins, UIKit resets the observer.
@MainActor private final class PointerInput: UIGestureRecognizer {
  weak var host: SessionView?
  let contacts: PointerSequence
  let node: UInt32
  var row: ExactScenePointerTarget
  private var finger: UITouch?
  private var target: NativeTarget?
  private var point = (position: "", samples: PointerSamples())
  private var pressure: CGFloat = 0
  private var device = 0
  private var frame: CADisplayLink?

  init(
    _ host: SessionView, _ contacts: PointerSequence, _ node: UInt32, _ row: ExactScenePointerTarget
  ) {
    self.host = host
    self.contacts = contacts
    self.node = node
    self.row = row
    super.init(target: nil, action: nil)
    cancelsTouchesInView = false
    delaysTouchesEnded = false
  }

  private func sample(_ touch: UITouch, keep: Bool = true) {
    let local = PointerSamples.location(touch, in: view)
    let client = PointerSamples.location(touch, in: host)
    if keep { point.samples.append(local, touch) }
    point.position = "\(local.x),\(local.y),\(client.x),\(client.y)"
    let maximum = touch.maximumPossibleForce
    let force = maximum > 0 ? touch.force : 0
    pressure = force > 0 ? min(1, force / maximum) : 0.5
  }

  private func post(_ event: SceneNativeEvent, ending: Bool = false) {
    guard let target else { return }
    host?.nativeInput(
      target, event,
      value:
        "\(point.position),\(ending ? 0 : pressure),\(ending ? "0" : "1"),\(device),\(contacts.id)"
        + point.samples.take())
  }

  override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent) {
    guard contacts.active == nil, let touch = touches.first, let hit = touch.view,
      sequence(first: hit, next: \.superview).first(where: hasPointer) === view,
      let snapshot = host?.snapshot, let input = snapshot.nativeTarget(node)
    else { return }
    contacts.active = self
    contacts.id = contacts.id == .max ? 1 : contacts.id + 1
    finger = touch
    target = input
    device = touch.type == .pencil ? 32 : touch.type == .indirectPointer ? 0 : 16
    sample(touch, keep: row.down != 0)
    let transform: ExactSceneTransform? = snapshot.row(node, .transform)
    if (transform?.touch_action ?? 0) & 3 == 1 { state = .began }
    if row.down != 0 { post(.pointerdown) }
  }

  override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent) {
    guard let finger, touches.contains(finger) else { return }
    if row.motion != 0, let history = PointerSamples.history(event, finger) {
      // UIKit includes the current point in its history.
      for touch in history {
        if point.samples.full {
          post(.pointermove)
          guard self.finger === finger else { return }
        }
        sample(touch)
      }
    } else {
      sample(finger, keep: false)
    }
    if row.motion != 0 && frame == nil {
      frame = CADisplayLink(target: self, selector: #selector(flush))
      frame?.add(to: .main, forMode: .common)
    }
  }

  @objc private func flush() {
    guard let frame else { return }
    frame.invalidate()
    self.frame = nil
    post(.pointermove)
  }

  private func finish(_ event: SceneNativeEvent) {
    guard finger != nil else { return }
    finger = nil
    if row.up != 0 { post(event, ending: true) }
    contacts.active = nil
    target = nil
  }

  override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent) {
    guard let finger, touches.contains(finger) else { return }
    flush()
    guard self.finger === finger else { return }
    sample(finger, keep: row.up != 0)
    finish(.pointerup)
    state = state == .possible ? .failed : .ended
  }

  override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent) {
    if let finger, touches.contains(finger) { cancel() }
  }

  func cancel() {
    guard finger != nil else { return }
    frame?.invalidate()
    frame = nil
    point.samples = PointerSamples()
    finish(.pointercancel)
    (view as? UIControl)?.cancelTracking(with: nil)
    if state == .began || state == .changed { state = .cancelled }
  }

  override func reset() {
    cancel()
    super.reset()
  }
}
