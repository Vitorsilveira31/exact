extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func find(_ name: String) -> UInt32 {
      guard let id = host.testIds.first(where: { $0.value == name })?.key else { fatalError(name) }
      return id
    }
    let sample = macDrawBitmap(CGSize(width: 96, height: 64), 1) { context in
      context.setFillColor(CGColor(red: 0.16, green: 0.48, blue: 0.9, alpha: 1))
      context.fill(CGRect(x: 0, y: 0, width: 96, height: 64))
      context.setFillColor(CGColor(red: 1, green: 0.84, blue: 0.2, alpha: 1))
      context.fillEllipse(in: CGRect(x: 13, y: 33, width: 20, height: 20))
      context.setFillColor(CGColor(red: 0.05, green: 0.65, blue: 0.55, alpha: 1))
      context.fill(CGRect(x: 0, y: 0, width: 96, height: 24))
    }!
    let pixels = NSBitmapImageRep(cgImage: sample)
    let png = pixels.representation(using: .png, properties: [:])!
    let url = "data:image/png;base64," + png.base64EncodedString()
    precondition(host.deliverFieldText(nodeId: find("source"), value: url))
    let deadline = Date().addingTimeInterval(5)
    while true {
      window.layoutIfNeeded()
      if let view = host.views[find("preview")] as? SceneImageView, let image = view.currentImage {
        precondition(image.width == 96 && image.height == 64)
        let decoded = NSBitmapImageRep(cgImage: image)
        precondition(decoded.colorAt(x: 23, y: 21)!.alphaComponent == 1)
        return
      }
      guard Date() < deadline else { fatalError("image from input did not load") }
      RunLoop.main.run(mode: .default, before: deadline)
    }
  }
}
