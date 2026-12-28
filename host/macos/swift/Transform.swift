extension Revision {
  var macTransformNodes: some Sequence<(UInt32, Bool)> {
    transforms.lazy.map { ($0.node, $0.transitions & 64 != 0) }
  }
}

extension ExactSceneTransform {
  var planarAngle: CGFloat {
    CGFloat(axis_z < 0 ? -angle : angle).remainder(dividingBy: 360)
  }

  /// The way from the frame's origin to the centre of a box drawn at `factors`.
  func centre(_ size: CGSize, at factors: CGPoint) -> CGPoint {
    let half = CGPoint(x: size.width / 2 * factors.x, y: size.height / 2 * factors.y)
    guard angle != 0 else { return half }
    return half.applying(CGAffineTransform(rotationAngle: planarAngle * .pi / 180))
  }

  // AppKit rotates about the frame origin. Keep the transformed centre on
  // the translated layout centre for placement, split columns and animation.
  func offset(_ size: CGSize) -> CGPoint {
    let centre = centre(size, at: factors)
    return CGPoint(
      x: CGFloat(tx) + size.width * (CGFloat(tx_pct) * 0.01 + 0.5) - centre.x,
      y: CGFloat(ty) + size.height * (CGFloat(ty_pct) * 0.01 + 0.5) - centre.y)
  }
}

func macScaleCollapsed(_ snapshot: Snapshot, _ id: UInt32) -> Bool {
  let row: ExactSceneTransform? = snapshot.row(id, .transform)
  return row.map { $0.scale == 0 || $0.scale_y == 0 } ?? false
}

@MainActor func placeMacView(
  _ view: NSView, _ layout: CGRect, _ id: UInt32, _ snapshot: Snapshot
) -> Bool {
  let layout = runFrame(view, layout)
  var frame = layout
  var angle: CGFloat = 0
  if let row: ExactSceneTransform = snapshot.row(id, .transform) {
    let scale = row.factors
    // Core folds the authored pivot into the centre-relative translation.
    // Visibility is settled before placement. A singular transform leaves stale input coordinates.
    guard scale.x != 0, scale.y != 0 else { return false }
    // Two negative factors are a half turn.
    angle = row.planarAngle + (scale.x < 0 ? 180 : 0)
    let offset = row.offset(layout.size)
    frame.origin.x += offset.x
    frame.origin.y += offset.y
    frame.size.width *= abs(scale.x)
    frame.size.height *= abs(scale.y)
  }
  // AppKit converts drawing, input and accessibility through the same bounds.
  // Restore the logical size when a transform disappears or a row is recycled.
  // AppKit reads the angle back from its affine matrix.
  let difference = (view.frameRotation - angle).remainder(dividingBy: 360)
  let rotated = abs(difference) > 16 * max(abs(angle), 1).ulp
  guard rotated || view.frame != frame || view.bounds.size != layout.size else {
    return false
  }
  if view.bounds.size != layout.size && !view.bounds.isEmpty {
    MacTransitions.settleScale(view)
  }
  let resized = view.bounds.size != layout.size || view.frame.size != frame.size
  if rotated { view.frameRotation = angle }
  if view.frame != frame { view.frame = frame }
  if view.bounds.size != layout.size { view.setBoundsSize(layout.size) }
  if resized { MacTransitions.recentreTurn(view) }
  return true
}

// A paragraph with a symbol inside it links the concrete overload.
@inline(__always) private func runFrame<T: NSView>(_: T, _ box: CGRect) -> CGRect { box }
