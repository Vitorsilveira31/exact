extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    window.layoutIfNeeded()
    guard let id = host.testIds.first(where: { $0.value == "wifi" })?.key,
      let replacingId = host.testIds.first(where: { $0.value == "replace" })?.key,
      let replacing = host.views[replacingId] as? SceneImageView,
      let buttonId = host.testIds.first(where: { $0.value == "toggle" })?.key,
      let view = host.views[id] as? SceneImageView,
      let button = host.views[buttonId] as? SceneControlView
    else { fatalError("missing Wi-Fi or toggle view") }
    let size = view.bounds.size
    let generation = view.incarnation
    let config = NSImage.SymbolConfiguration(pointSize: 32, weight: .regular)
    var first: Data?
    for (turn, level) in [0.0, 1.0, 0.0].enumerated() {
      if turn > 0, !button.accessibilityPerformPress() { fatalError("toggle failed") }
      window.layoutIfNeeded()
      guard host.views[id] === view && view.incarnation == generation && view.bounds.size == size
      else { fatalError("Wi-Fi view replaced or resized") }
      guard let actual = view.currentImage else { fatalError("missing Wi-Fi bitmap") }
      let symbol = NSImage(
        systemSymbolName: "wifi", variableValue: level, accessibilityDescription: "Wi-Fi")!
        .withSymbolConfiguration(config)!
      func pixels(_ symbol: NSImage) -> Data {
        macDrawBitmap(
          size, CGFloat(actual.width) / size.width, CGColorSpace(name: CGColorSpace.sRGB)!
        ) { ctx in
          let rect = CGRect(origin: .zero, size: size)
          symbol.draw(
            in: view.symbolRect(symbol.size, in: rect), from: .zero, operation: .sourceOver,
            fraction: 1, respectFlipped: false,
            hints: [.userInterfaceLayoutDirection: view.userInterfaceLayoutDirection.rawValue])
          ctx.setBlendMode(.sourceIn)
          ctx.setFillColor(packedNSColor(0xff00_00ff).cgColor)
          ctx.fill(rect)
        }!.dataProvider!.data! as Data
      }
      let expected = pixels(symbol)
      if turn == 1 && first == expected { fatalError("Wi-Fi has no variable layers") }
      guard actual.dataProvider!.data! as Data == expected else {
        fatalError("wrong Wi-Fi pixels at \(level), size \(size), width \(actual.width)")
      }
      guard let glyph = replacing.subviews.compactMap({ ($0 as? NSImageView)?.image }).first,
        pixels(glyph) == expected
      else { fatalError("wrong replacement pixels at \(level)") }
      first = first ?? expected
    }
  }
}
