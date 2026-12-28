extension ImageLoadMain {
  static func checkVariableSymbol() {
    checkSymbol("wifi", variable: true)
    checkSymbol("star", variable: false)
  }

  static func checkSymbol(_ name: String, variable: Bool) {
    let host = SessionView(frame: CGRect(x: 0, y: 0, width: 48, height: 48))
    let snap = host.snapshot!
    let view = SceneImageView(frame: host.bounds)
    host.addSubview(view)
    host.views[1] = view
    snap.nodes[1] = ExactSceneNode(node: 1, generation: 1)
    snap.setSource(1, kind: 2, source: name)
    let font = UIFont.systemFont(ofSize: 32)
    snap.fonts[1] = font
    let config = UIImage.SymbolConfiguration(font: font)
    let reference = UIImageView(frame: view.frame)
    reference.contentMode = .scaleAspectFit
    reference.tintColor = .red
    let format = UIGraphicsImageRendererFormat()
    format.scale = 1
    let renderer = UIGraphicsImageRenderer(size: view.bounds.size, format: format)
    func pixels(_ image: UIImageView) -> Data {
      renderer.image { image.layer.render(in: $0.cgContext) }.pngData()!
    }
    var first: Data?
    for level: Float? in [0, 1, 0, 0.375, 0.625, nil] {
      let value = level.map { ($0.bitPattern + 1) << 2 } ?? 0
      snap.styles[1] = ExactSceneImageStyle(
        tint: 1, light: 0xff00_00ff, dark: 0xff00_00ff,
        palette_count: value)
      host.imageFace(1)
      let deadline = Date().addingTimeInterval(3)
      while host.eventLog.isEmpty && Date() < deadline {
        RunLoop.main.run(mode: .default, before: deadline)
      }
      reference.image =
        level.map {
          UIImage(systemName: name, variableValue: Double($0), configuration: config)!
        } ?? UIImage(systemName: name, withConfiguration: config)!
      let expected = pixels(reference)
      if level == 1 { check((expected != first) == variable, "unexpected layers for \(name)") }
      let frame = "\(name) at \(String(describing: level))"
      check(pixels(view) == expected, "wrong pixels for \(frame)")
      check(host.pendingImageSizes.isEmpty && host.sizeReports.count == 1, "\(frame) resized")
      check(host.eventLog.count == 1 && host.eventLog[0].3 == .load, "\(frame) reloaded")
      first = first ?? expected
    }
  }
}
