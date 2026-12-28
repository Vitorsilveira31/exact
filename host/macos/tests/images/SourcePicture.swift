extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func find(_ name: String) -> UInt32? {
      host.testIds.first(where: { $0.value == name })?.key
    }
    let deadline = Date().addingTimeInterval(10)
    while true {
      window.layoutIfNeeded()
      if let id = find("photo"), let view = host.views[id] as? SceneImageView,
        let image = view.currentImage
      {
        precondition(image.width == 40 && image.height == 20)
        let loader = macWindowImages(host).loader
        precondition(loader.decodedBytes > 0)
        precondition(host.deliverFieldText(nodeId: find("shown")!, value: "no"))
        precondition(find("photo") == nil)
        while loader.decodedBytes > 0 && Date() < deadline {
          RunLoop.main.run(mode: .default, before: deadline)
        }
        precondition(loader.decodedBytes == 0, "closed gate kept decoded pixels")
        return
      }
      guard Date() < deadline else { fatalError("missing thumbnail") }
      RunLoop.main.run(mode: .default, before: deadline)
    }
  }
}
