extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("no window") }
    func control(_ name: String) -> SceneControlView {
      let id = host.testIds.first { $0.value == name }!.key
      return host.views[id] as! SceneControlView
    }
    func check(_ name: String, _ light: UInt32, _ dark: UInt32) {
      let face = control(name).subviews.compactMap { $0 as? MacButtonFace }.first!
      let pair = face.cell.representedObject as? [UInt32]
      let wanted = [light << 8 | 0xff, dark << 8 | 0xff]
      if pair != wanted { fatalError("\(name) has \(pair ?? []), not \(wanted)") }
    }
    for (step, accent) in [(0, (0x7c47d9, 0xc5a9ff)), (1, (0x677823, 0xb2cb52))] {
      if step == 1 {
        if !control("lime").accessibilityPerformPress() { fatalError("no press") }
        window.layoutIfNeeded()
      }
      check("lime", UInt32(accent.0), UInt32(accent.1))
      check("auto", UInt32(accent.0), UInt32(accent.1))
      check("own", 0xe0218a, 0xff69b4)
    }
  }
}
