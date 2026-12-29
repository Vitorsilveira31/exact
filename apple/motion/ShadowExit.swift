import UIKit

@inline(__always) private func hasStyledScrollEdge(_: some UIView) -> Bool { false }
private func outerShadowLayers(_: some UIView, _: UInt32) -> [CALayer] { [] }

@MainActor
func drawDisplayedExit(
  _ view: UIView, over paint: CALayer?, from presented: CALayer?, bounds: CGRect,
  in context: CGContext, motion: MotionHost, session: SessionView
) -> Bool {
  // Layer rendering omits shadows and scroll-edge effects.
  func needsDisplayCapture(_ layer: CALayer) -> Bool {
    if layer.shadowOpacity > 0 { return true }
    if #available(iOS 26.0, *), let owner = layer.delegate as? UIView,
      hasStyledScrollEdge(owner)
        || owner.interactions.contains(where: { $0 is UIScrollEdgeElementContainerInteraction })
    {
      return true
    }
    return layer.sublayers?.contains(where: needsDisplayCapture) == true
  }
  guard presented?.bounds == bounds, needsDisplayCapture(view.layer) else { return false }
  paint?.render(in: context)
  let rect = CGRect(origin: .zero, size: bounds.size)
  guard view.drawHierarchy(in: rect, afterScreenUpdates: false) else {
    // Discard partial pixels before the caller redraws both layers.
    context.clear(rect)
    return false
  }
  for (id, state) in motion.pressStates where state.phase == .tapped {
    guard state.row.flags == MotionPressFlag.hasScale,
      let button = state.control, button === session.views[id], button.isEnabled,
      let backing = motion.paintLayerFor(id, on: session), outerShadowLayers(session, id).isEmpty
    else { continue }
    drawRelease(button, backing, inside: view, in: context)
  }
  return true
}

// The last displayed frame can predate touch-up. A shrinking press fits entirely
// inside its opaque resting face, so just that face and its label can be replaced.
@MainActor
private func drawRelease(
  _ button: UIControl, _ backing: CALayer, inside view: UIView, in ctx: CGContext
) {
  let face = button.layer
  let key = "exact.press.transform"
  func plain(_ layer: CALayer) -> Bool {
    !layer.isHidden && layer.opacity == 1 && layer.mask == nil && layer.shadowOpacity == 0
      && CATransform3DIsIdentity(layer.transform)
      && CATransform3DIsIdentity(layer.sublayerTransform)
      && !(layer.delegate is UIVisualEffectView)
  }
  func releasing(_ layer: CALayer) -> Bool {
    guard plain(layer), layer.animationKeys() == [key],
      let curve = layer.animation(forKey: key) as? CABasicAnimation, curve.fillMode != .backwards,
      let start = (curve.fromValue as? NSValue)?.caTransform3DValue,
      let end = (curve.toValue as? NSValue)?.caTransform3DValue,
      start.m11 > 0, start.m11 < 1, CATransform3DIsIdentity(end)
    else { return false }
    return CATransform3DEqualToTransform(start, CATransform3DMakeScale(start.m11, start.m11, 1))
  }
  guard button !== view, button.isDescendant(of: view), let parent = face.superlayer,
    parent.sublayers == [backing, face], backing.zPosition == face.zPosition,
    backing.bounds == face.bounds, backing.position == face.position,
    backing.anchorPoint == face.anchorPoint, face.anchorPoint == CGPoint(x: 0.5, y: 0.5),
    backing.backgroundColor?.alpha == 1, backing.contents == nil, backing.sublayers == nil,
    releasing(face), releasing(backing)
  else { return }
  let frame = face.convert(face.bounds, to: view.layer)
  for layer in sequence(first: parent, next: \.superlayer) {
    guard plain(layer), layer.animationKeys()?.isEmpty != false,
      layer.convert(layer.bounds, to: view.layer).contains(frame),
      !layer.masksToBounds || layer.cornerRadius == 0
    else { return }
    if layer === view.layer { break }
    guard let siblings = layer.superlayer?.sublayers, siblings.last === layer,
      siblings.allSatisfy({ $0.zPosition <= layer.zPosition })
    else { return }
  }
  ctx.saveGState()
  ctx.translateBy(x: -view.bounds.minX, y: -view.bounds.minY)
  ctx.clip(to: frame)
  ctx.translateBy(x: frame.minX - face.bounds.minX, y: frame.minY - face.bounds.minY)
  backing.render(in: ctx)
  face.render(in: ctx)
  ctx.restoreGState()
}
