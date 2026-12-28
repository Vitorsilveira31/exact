func systemBackground(_ light: UInt32, _ dark: UInt32) -> UIColor? {
  switch (light, dark) {
  case (0xff38_3cff, 0xff42_45ff): return .systemRed
  case (0x3c3c_4399, 0xebeb_f599): return .secondaryLabel
  default: return nil
  }
}

@main @MainActor struct SystemBackground {
  static func rgba(_ colour: UIColor) -> [Int] {
    var (r, g, b, a) = (CGFloat(0), CGFloat(0), CGFloat(0), CGFloat(0))
    precondition(colour.getRed(&r, green: &g, blue: &b, alpha: &a))
    return [r, g, b, a].map { Int(($0 * 255).rounded()) }
  }

  static func main() {
    let host = SessionView(frame: CGRect(x: 0, y: 0, width: 300, height: 300))
    let scene = host.snapshot!
    let red: (UInt32, UInt32) = (0xff38_3cff, 0xff42_45ff)
    // A box takes the paint directly, or a layer of its own with a border.
    let rows: [(UInt32, (UInt32, UInt32), Float)] = [
      (1, red, 0), (2, red, 2), (3, (0x3c3c_4399, 0xebeb_f599), 0),
      (4, (0xff38_3cff, 0xff42_46ff), 0),
    ]
    for (id, (light, dark), border) in rows {
      let box = SceneBox(frame: CGRect(x: 0, y: 0, width: 120, height: 40))
      (box.host, box.tag) = (host, Int(id))
      host.views[id] = box
      host.addSubview(box)
      var node = ExactSceneNode()
      (node.node, node.width, node.height) = (id, 120, 40)
      scene.nodes[id] = node
      var paint = ExactScenePaint()
      (paint.background_light, paint.background_dark) = (light, dark)
      (paint.top, paint.top_light, paint.top_dark) = (border, 0xff, 0xff)
      scene.paints[id] = paint
    }
    var reds = Set<[Int]>()
    for style in [UIUserInterfaceStyle.light, .dark, .light] {
      for contrast in [UIAccessibilityContrast.normal, .high, .normal] {
        host.traitOverrides.userInterfaceStyle = style
        host.traitOverrides.accessibilityContrast = contrast
        host.traitOverrides.userInterfaceLevel = .elevated
        host.updateTraitsIfNeeded()
        for (id, _, _) in rows { host.style(id) }
        let traits = host.traitCollection.modifyingTraits { $0.userInterfaceLevel = .base }
        func shown(_ id: UInt32) -> [Int] {
          let layer = host.layers[id]?.backgroundColor.map { UIColor(cgColor: $0) }
          let colour = layer ?? host.views[id]!.backgroundColor!
          return rgba(colour.resolvedColor(with: host.traitCollection))
        }
        precondition(host.layers[2] != nil && host.layers[1] == nil)
        let (dark, high) = (style == .dark, contrast == .high)
        let pair = dark ? [255, 66, 69, 255] : [255, 56, 60, 255]
        let red = high ? rgba(UIColor.systemRed.resolvedColor(with: traits)) : pair
        precondition(shown(1) == red && shown(2) == red, "\(shown(1)) \(shown(2)) \(red)")
        let quiet = dark ? [235, 235, 245, 153] : [60, 60, 67, 153]
        let label = high ? rgba(UIColor.secondaryLabel.resolvedColor(with: traits)) : quiet
        precondition(shown(3) == label, "\(shown(3)) \(label)")
        precondition(shown(4) == (dark ? [255, 66, 70, 255] : pair), "\(shown(4))")
        reds.insert(red)
      }
    }
    precondition(reds.count == 4)
  }
}
