import ObjectiveC
import UIKit

/// VoiceOver adjusts a separator from its position. A spinbutton can start without a number.
@MainActor
private func adjusts(_ session: SessionView, _ scene: Snapshot, _ node: ExactSceneNode) -> Bool {
  let heard = SceneFlag.fieldKey | SceneFlag.focusable
  guard node.flags & (heard | SceneFlag.disabled) == heard else { return false }
  let role = scene.role(node.node)
  return role == .spinbutton
    || role == .separator && session.accessState(node.node) & SceneState.valued != 0
}

// Linked for a keyboard-controlled separator and for an app's own spinbutton. Refresh the input
// target when VoiceOver acts, but never transfer a delayed adjustment to a recycled view.
@MainActor
private final class SeparatorAdjustment {
  static let token = NSObject()
  static func key() -> UnsafeRawPointer {
    UnsafeRawPointer(Unmanaged.passUnretained(token).toOpaque())
  }

  weak var session: SessionView?
  weak var view: UIView?
  let id: UInt32
  let generation: UInt32

  init(_ session: SessionView, _ view: UIView, _ id: UInt32, _ generation: UInt32) {
    self.session = session
    self.view = view
    self.id = id
    self.generation = generation
  }

  /// The `aria-valuetext` of a spinbutton, or its number.
  var spoken: String? {
    guard let scene = session?.snapshot, scene.role(id) == .spinbutton,
      scene.node(id)?.generation == generation
    else { return nil }
    let text = scene.text(id)
    return text.isEmpty ? nil : text
  }

  func step(_ increment: Bool) {
    guard let session, let view, session.views[id] === view,
      let snap = session.snapshot, let node = snap.node(id), node.generation == generation,
      adjusts(session, snap, node), !snap.inert(id), !view.accessibilityElementsHidden,
      !view.isHidden, view.isAccessibilityElement,
      !session.accessPathHidden(id, in: snap, covered: coveredControllerRoots(session)),
      let target = snap.nativeTarget(id)
    else { return }
    let key: String
    if snap.role(id) == .spinbutton {
      key = increment ? "ArrowUp" : "ArrowDown"
    } else if session.accessState(id) & SceneState.vertical != 0 {
      key = increment ? "ArrowRight" : "ArrowLeft"
    } else {
      key = increment ? "ArrowDown" : "ArrowUp"
    }
    // VoiceOver reads the value as soon as this returns.
    if session.postNativeInput(target, .key, value: "\(key)\n\(key)\nfalse\nfalse") {
      session.runPosted(shown: true, immediately: true)
    }
  }
}

// UIKit does not always forward accessibilityIncrement and accessibilityDecrement
// to the block properties. Own those methods on the element itself. Look up the
// binding at dispatch so reuse and reset cannot leave a captured target behind.
// Links.swift makes `SeparatorBase` a `KeyBox` where a box can take the focus.
private final class SeparatorBox: SeparatorBase {
  private var binding: SeparatorAdjustment? {
    objc_getAssociatedObject(self, SeparatorAdjustment.key()) as? SeparatorAdjustment
  }
  // Read at each request, because VoiceOver asks again right after an adjustment.
  override var accessibilityValue: String? {
    get { binding?.spoken ?? super.accessibilityValue }
    set { super.accessibilityValue = newValue }
  }
  override func accessibilityIncrement() { binding?.step(true) }
  override func accessibilityDecrement() { binding?.step(false) }
}

/// The class follows the `keydown` handler, which an element keeps. Its role can change while its
/// view is mounted.
@MainActor
func separatorViewType(_ session: SessionView, _ id: UInt32, _ type: UIView.Type) -> UIView.Type {
  guard #available(iOS 17.0, *), type == PlatformBox.self,
    let flags = session.snapshot?.node(id)?.flags, flags & SceneFlag.fieldKey != 0
  else { return type }
  return SeparatorBox.self
}

@MainActor
func syncSeparatorHook(_ session: SessionView, _ view: UIView, _ id: UInt32, _ reset: Bool) {
  let key = SeparatorAdjustment.key()
  let previous = objc_getAssociatedObject(view, key) as? SeparatorAdjustment
  let scene = session.snapshot
  let node = reset ? nil : scene?.node(id)
  let adjustable = scene.map { scene in node.map { adjusts(session, scene, $0) } ?? false } ?? false
  // A disabled spinbutton still has a value to read.
  guard let scene, let node, adjustable || scene.role(id) == .spinbutton else {
    if previous != nil {
      view.accessibilityTraits.remove(.adjustable)
      if #available(iOS 17.0, *), !(view is SeparatorBox) {
        view.accessibilityIncrementBlock = nil
        view.accessibilityDecrementBlock = nil
      }
      objc_setAssociatedObject(view, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
    return
  }
  if #available(iOS 17.0, *) {
    if adjustable { view.accessibilityTraits.insert(.adjustable) }
    if previous?.id == id && previous?.generation == node.generation
      && previous?.session === session
    {
      return
    }
    let action = SeparatorAdjustment(session, view, id, node.generation)
    objc_setAssociatedObject(view, key, action, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    if view is SeparatorBox { return }
    view.accessibilityIncrementBlock = { [weak action] in action?.step(true) }
    view.accessibilityDecrementBlock = { [weak action] in action?.step(false) }
  }
}
