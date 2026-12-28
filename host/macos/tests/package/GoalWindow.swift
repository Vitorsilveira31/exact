extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("Missing goal window") }
    let deadline = Date().addingTimeInterval(15)
    func pixels(_ view: NSView) -> Data {
      let image = view.bitmapImageRepForCachingDisplay(in: view.bounds)!
      view.cacheDisplay(in: view.bounds, to: image)
      return Data(bytes: image.bitmapData!, count: image.bytesPerRow * image.pixelsHigh)
    }
    // Each step draws the ring or its center differently.
    var seen = Set<Data>()
    for (name, count) in [("", 6), ("Symbol", 6), ("Empty", 0), ("Full", 10)] {
      if !name.isEmpty {
        guard let id = host.views.keys.first(where: { host.snapshot?.name($0) == name }),
          host.performAccessiblePress(id)
        else { fatalError("Missing button \(name)") }
      }
      while true {
        window.layoutIfNeeded()
        let containers = host.views.values.compactMap { $0 as? SceneNativeViewContainer }
        if containers.count == 1, let face = containers[0].subviews.first,
          face.accessibilityValue() as? Double == Double(count),
          seen.insert(pixels(face)).inserted
        {
          precondition(face.window === window && !face.isHiddenOrHasHiddenAncestor)
          precondition(face.bounds.size == CGSize(width: 64, height: 64))
          precondition(!containers[0].isAccessibilityElement() && face.isAccessibilityElement())
          precondition(face.accessibilityLabel() == "Daily goal")
          break
        }
        if Date() > deadline { fatalError("Expected mounted goal at \(count) after \(name)") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
  }
}
