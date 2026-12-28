import CoreGraphics

/// Where a scroll view goes on one axis to show a target, in an unobscured `port` that starts
/// `lead` after the offset. The target gets as much of its clearance as fits. The nearest
/// alignment answers nil when the target is visible or spans the port.
func revealOffset(
  _ current: CGFloat, _ port: CGFloat, after lead: CGFloat = 0,
  _ start: CGFloat, _ end: CGFloat, _ minEdge: CGFloat, _ maxEdge: CGFloat, _ alignment: UInt32
) -> CGFloat? {
  let spare = max(0, port - (maxEdge - minEdge))
  let scale = start + end > spare ? spare / (start + end) : 1
  let lo = minEdge - start * scale - lead
  let hi = maxEdge + end * scale - lead
  switch alignment {
  case 0: return lo
  case 1: return (lo + hi - port) / 2
  case 2: return hi - port
  default:
    let before = lo < current
    let after = hi > current + port
    if before == after { return nil }
    return before == (hi - lo <= port) ? lo : hi - port
  }
}
