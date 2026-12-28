import UIKit

// A separate type distinguishes the owner's clip from overflow masks on containers.
private final class LeafMask: CAShapeLayer {
  var original: CAShapeLayer?
}

@MainActor func leafClipContains(_ view: UIView, _ point: CGPoint) -> Bool {
  guard let mask = view.layer.mask as? LeafMask else { return true }
  return mask.path?.contains(point) == true
}

@MainActor func buttonClipContains(_ button: UIButton, _ point: CGPoint) -> Bool {
  leafClipContains(button, point)
}

@MainActor func clearButtonClip(_ button: UIButton) {
  resetLeafClip(button.layer)
}

extension ExactInsetClip {
  func rect(_ bounds: CGRect) -> CGRect {
    func edge(_ value: Float, _ bit: UInt32, _ extent: CGFloat) -> CGFloat {
      percent & bit == 0 ? CGFloat(value) : CGFloat(value) / 100 * extent
    }
    let x = edge(left, 8, bounds.width)
    let y = edge(top, 1, bounds.height)
    let w = bounds.width - x - edge(right, 2, bounds.width)
    let h = bounds.height - y - edge(bottom, 4, bounds.height)
    return CGRect(x: bounds.minX + x, y: bounds.minY + y, width: max(0, w), height: max(0, h))
  }
}

@MainActor func resetLeafClip(_ layer: CALayer) {
  if layer.mask is LeafMask { layer.mask = nil }
}

@MainActor func removeLeafClip(_ layer: CALayer) {
  if let mask = layer.mask as? LeafMask { layer.mask = mask.original }
}

@MainActor func maskLeaf(_ layer: CALayer, _ clip: ExactInsetClip?) {
  guard let clip else {
    removeLeafClip(layer)
    return
  }
  let mask = (layer.mask as? LeafMask) ?? LeafMask()
  if layer.mask !== mask { mask.original = layer.mask as? CAShapeLayer }
  suppressLayerActions(mask)
  mask.frame = layer.bounds
  let rect = clip.rect(mask.bounds)
  let path = rect.isEmpty ? CGMutablePath() : CGPath(rect: rect, transform: nil)
  mask.path = mask.original?.path?.intersection(path) ?? path
  if layer.mask !== mask { layer.mask = mask }
}

// Restore the overflow and paint masks before style decides which layers it can reuse.
@MainActor func prepareLeafClip(_ host: SessionView, _ id: UInt32) {
  if let view = host.views[id] { removeLeafClip(view.layer) }
  if let layer = host.layers[id] { removeLeafClip(layer) }
}

@MainActor func applyLeafClip(_ host: SessionView, _ id: UInt32) {
  guard let snapshot = host.snapshot, let view = host.views[id] else { return }
  let clip = exact_snapshot_inset_clip(snapshot.raw, id)?.pointee
  maskLeaf(view.layer, clip)
  if let layer = host.layers[id] { maskLeaf(layer, clip) }
}

@MainActor func mountLeafClip(_ host: SessionView, _ id: UInt32) {
  applyLeafClip(host, id)
}

@MainActor func hasLeafClip(_ view: UIView) -> Bool {
  view.layer.mask is LeafMask
}
