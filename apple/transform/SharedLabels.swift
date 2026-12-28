#if os(macOS)
  import AppKit
#else
  import UIKit

  @inline(__always) private func skipsTransitions(_: some UIView) -> Bool { false }
#endif

/// Only the names cross the scene boundary. Sample positions while the old
/// hierarchy still exists, including the scroll offsets of its ancestors.
@MainActor private struct LabelPosition {
  let id: UInt32
  let generation: UInt32
  let point: CGPoint
  let layer: CALayer
  #if os(macOS)
    let parent: NSView
  #else
    let parent: UIView
  #endif

  static func names(_ scene: Snapshot) -> [(UInt32, String)] {
    var names: [(UInt32, String)] = []
    withUnsafeMutablePointer(to: &names) { pointer in
      exact_snapshot_visit_shared_labels(scene.raw, pointer) { context, id, bytes, count in
        context!.assumingMemoryBound(to: [(UInt32, String)].self).pointee.append(
          (id, String(decoding: UnsafeBufferPointer(start: bytes, count: count), as: UTF8.self)))
      }
    }
    return names
  }

  static func holders(_ host: SessionView, _ scene: Snapshot, presented: Bool)
    -> [String: LabelPosition]
  {
    var result: [String: LabelPosition] = [:]
    var seen = Set<String>()
    for (id, name) in names(scene) {
      guard let node = scene.node(id), let view = host.views[id], let parent = view.superview,
        view.window === host.window, !view.isHidden, !scene.inert(id),
        let layer = view.layer as CALayer?, !layer.bounds.isEmpty
      else { continue }
      #if os(macOS)
        guard !view.isHiddenOrHasHiddenAncestor, !view.visibleRect.isEmpty else { continue }
      #else
        var box = view
        var visible = view.bounds
        while let outer = box.superview {
          visible = box.convert(visible, to: outer)
          if outer.isHidden || outer.alpha == 0 {
            visible = .null
            break
          }
          if outer.clipsToBounds || outer === host { visible = visible.intersection(outer.bounds) }
          box = outer
        }
        guard !visible.isEmpty else { continue }
      #endif
      guard seen.insert(name).inserted else {
        result[name] = nil
        continue
      }
      guard node.kind == SceneKind.text.rawValue else { continue }
      let shown = presented ? layer.presentation() ?? layer : layer
      let bounds = shown.bounds
      let leading = node.flags & SceneFlag.layoutRtl == 0 ? bounds.minX : bounds.maxX
      let anchor = CGPoint(x: leading, y: bounds.midY)
      var point = view.convert(anchor, to: nil)
      if shown !== layer {
        // Use the view hierarchy for the model. AppKit can attach a new
        // backing layer to its parent only after this commit.
        let live = shown.convert(anchor, to: shown.superlayer)
        let model = layer.convert(anchor, to: layer.superlayer)
        var location = view.convert(anchor, to: parent)
        location.x += live.x - model.x
        location.y += live.y - model.y
        point = parent.convert(location, to: nil)
      }
      result[name] = LabelPosition(
        id: id, generation: node.generation, point: point, layer: layer, parent: parent)
    }
    return result
  }

  func move(from old: LabelPosition, in scene: Snapshot) {
    guard old.id != id || old.generation != generation,
      let row: ExactSceneTransform = scene.row(id, .transform), row.transitions & 16 != 0,
      !row.layout_timing.disabled, row.layout_timing.duration + row.layout_timing.delay > 0
    else { return }
    let start = parent.convert(old.point, from: nil)
    let end = parent.convert(point, from: nil)
    let delta = CGPoint(x: start.x - end.x, y: start.y - end.y)
    guard delta != .zero else { return }
    // A newly inserted AppKit layer can still be detached. Its clock
    // will inherit the parent’s speed and offset when AppKit attaches it.
    let clock = (parent.layer as CALayer?) ?? layer
    let now = clock.convertTime(CACurrentMediaTime(), from: nil)
    let move = row.layout_timing.animation("position", from: delta, to: CGPoint.zero, now: now)
    move.isAdditive = true
    layer.add(move, forKey: "exact.label")
    // Draw over the arriving field without moving either view in the focus order.
    let front = row.layout_timing.animation("zPosition", from: 1, to: 1, now: now)
    front.isAdditive = true
    layer.add(front, forKey: "exact.label.front")
  }
}

@MainActor func stopLabel(_ layer: CALayer) {
  layer.removeAnimation(forKey: "exact.label")
  layer.removeAnimation(forKey: "exact.label.front")
}

@MainActor func captureLabels(_ host: SessionView, _ scene: Snapshot, _ enabled: Bool)
  -> (() -> Void)?
{
  #if os(macOS)
    let reduced = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
  #else
    let reduced = UIAccessibility.isReduceMotionEnabled
  #endif
  guard enabled, !reduced, !skipsTransitions(host), let window = host.window else {
    for (id, _) in LabelPosition.names(scene) {
      if let layer = host.views[id]?.layer { stopLabel(layer) }
    }
    return nil
  }
  let before = LabelPosition.holders(host, scene, presented: true)
  guard !before.isEmpty else { return nil }
  return {
    guard host.window === window else { return }
    let after = LabelPosition.holders(host, scene, presented: false)
    for (name, old) in before {
      if after[name]?.layer !== old.layer {
        stopLabel(old.layer)
      }
      after[name]?.move(from: old, in: scene)
    }
  }
}
