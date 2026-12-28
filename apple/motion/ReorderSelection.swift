import QuartzCore

/// Show the selected rows that move with the held one as layers of its `lift`, and return the
/// rows to hide beneath them. A row keeps its layer when it leaves the window.
@MainActor
func selectedRows(_ session: GestureSessionHost, on lift: CALayer, in host: SessionView)
  -> [UInt32]
{
  var rows: [(name: String, row: UInt32, y: Double)] = []
  withUnsafeMutablePointer(to: &rows) { ptr in
    exact_gesture_reorder_companions(session.raw, ptr) { ctx, id, y in
      ctx?.assumingMemoryBound(to: [(name: String, row: UInt32, y: Double)].self).pointee
        .append((String(id >> 32), UInt32(truncatingIfNeeded: id), y))
    }
  }
  let old = lift.sublayers ?? []
  let shadow = CGMutablePath()
  shadow.addRect(lift.bounds)
  for (name, row, y) in rows {
    guard let layer = old.first(where: { $0.name == name }) ?? selectedRow(session, row, in: host)
    else { continue }
    if layer.superlayer == nil {
      layer.name = name
      lift.addSublayer(layer)
    }
    layer.frame.origin = CGPoint(x: 0, y: y)
    shadow.addRect(layer.frame)
  }
  for layer in old where !rows.contains(where: { $0.name == layer.name }) {
    layer.removeFromSuperlayer()
  }
  lift.shadowPath = shadow
  return rows.map(\.row).filter { $0 != 0 }
}

@MainActor
private func selectedRow(_ session: GestureSessionHost, _ row: UInt32, in host: SessionView)
  -> CALayer?
{
  var rect = [Double](repeating: 0, count: 4)
  guard row != 0, host.measureReorderRow(row, &rect) else { return nil }
  let size = CGSize(width: rect[2], height: rect[3])
  let layer = session.reorderImage(row, size, in: host)
  layer?.frame.size = size
  return layer
}
