extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func id(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    for stacked in [false, true, false] {
      window.layoutIfNeeded()
      for direction in ["ltr", "rtl"] {
        for side in ["start", "center", "end"] {
          let name = "\(direction)-\(side)"
          let button = host.views[id(name)]!
          let face = button.subviews.compactMap { $0 as? MacButtonFace }.first!
          let cell = face.cell
          let image = cell.imageRect(forBounds: face.bounds)
          let title = cell.titleRect(forBounds: face.bounds)
          let caption = title.union(image)
          let gap = max(image.minX - title.maxX, title.minX - image.maxX)
          let left = (side == "start") == (direction == "ltr")
          let placed =
            side == "center"
            ? abs(caption.midX - face.bounds.midX) < 2
            : left ? caption.minX < 25 : caption.maxX > face.bounds.width - 25
          let together = stacked ? abs(image.midX - title.midX) < 2 : (-2...10).contains(gap)
          guard placed, together, face.bounds.width > 250, !image.isEmpty,
            stacked == (cell.imagePosition == .imageBelow)
          else { fatalError("\(name) stacked \(stacked) \(face.bounds) \(image) \(title)") }
        }
      }
      precondition(host.performAccessiblePress(id("turn")))
    }
  }
}
