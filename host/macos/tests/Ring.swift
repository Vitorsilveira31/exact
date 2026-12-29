import AppKit

func strokes(_ layer: CALayer) -> [CAShapeLayer] {
  if let shape = layer as? CAShapeLayer { return [shape] }
  return (layer.sublayers ?? []).flatMap(strokes)
}

_ = NSApplication.shared
let view = SceneVectorView(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
let store = MacVectorStore(data: ring)
let site = ring.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: 4, as: UInt32.self) }
for name: NSAppearance.Name in [.aqua, .darkAqua] {
  let appearance = NSAppearance(named: name)!
  view.appearance = appearance
  var outline: CGPath?
  for percent in [30, 70] {
    view.configure(
      site: site, store: store, currentLight: 7, currentDark: 7, hasCurrent: true, currentKind: 2,
      label: ""
    ) { _, what, node in
      if what == 2 { return MacVectorInk.read(2, 7, 7) }
      if what == 8 { view.setDashes(node!, ";\(percent) 100") }
      return nil
    }
    view.drawLayers()
    let layers = strokes(view.layer!)
    precondition(layers.count == 2)
    let arc = layers[1]
    appearance.performAsCurrentDrawingAppearance {
      precondition(layers[0].strokeColor == NSColor.tertiarySystemFill.cgColor)
      precondition(arc.strokeColor == NSColor.controlAccentColor.cgColor)
    }
    precondition(layers[0].lineDashPattern == nil)
    let dash = arc.lineDashPattern!
    precondition(abs(dash[0].doubleValue / dash[1].doubleValue - Double(percent) / 100) < 0.001)
    if let outline { precondition(arc.path === outline) }
    outline = arc.path
  }
}
