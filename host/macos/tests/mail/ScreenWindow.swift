/// Stands in for AppKit's full screen, which needs a Space of its own.
class ScreenWindow: NSWindow {
  var full = false
  var toggles = 0
  var hidden = false
  var minimized = false
  var fixed = false
  override var isVisible: Bool { !hidden }
  override var isMiniaturized: Bool { minimized }
  override var styleMask: NSWindow.StyleMask {
    get {
      let mask = full ? super.styleMask.union(.fullScreen) : super.styleMask
      return fixed ? mask.subtracting(.resizable) : mask
    }
    set { super.styleMask = newValue.subtracting(.fullScreen) }
  }
  override func toggleFullScreen(_ sender: Any?) { toggles += 1 }

  func finish(_ full: Bool) {
    self.full = full
    let name =
      full ? NSWindow.didEnterFullScreenNotification : NSWindow.didExitFullScreenNotification
    NotificationCenter.default.post(name: name, object: self)
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong owner")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(30)
      while !ready() {
        if Date() > limit {
          fatalError("waiting for \(label): \(text("fact")), \(window.toggles) toggles")
        }
        window.layoutIfNeeded()
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
      }
    }
    var asked = 0
    func press(_ name: String, toggles: Int) {
      guard let node = find(name), host.performAccessiblePress(node) else {
        fatalError("press \(name) refused")
      }
      asked += 1
      // The page sets the opacity last, so the window has handled the full screen command.
      until("press \(asked)") { abs(window.alphaValue - (1 - CGFloat(asked) / 20)) < 0.01 }
      guard window.toggles == toggles else {
        fatalError("\(window.toggles) toggles after press \(asked), not \(toggles)")
      }
    }
    func fact(_ value: String) { until(value) { text("fact") == value } }

    fact("window browser")
    press("toggle", toggles: 1)
    guard text("fact") == "window browser" else { fatalError("the command changed the fact") }
    // During the animation the window has the style but not yet the screen.
    window.full = true
    host.needsLayout = true
    window.layoutIfNeeded()
    press("toggle", toggles: 1)
    guard text("fact") == "window browser" else { fatalError("the fact ran ahead") }
    window.finish(true)
    fact("full fullscreen")
    press("enter", toggles: 1)
    press("toggle", toggles: 2)
    window.finish(false)
    fact("window browser")
    // The green button.
    window.finish(true)
    fact("full fullscreen")
    window.finish(false)
    fact("window browser")
    let refusals: [(Bool) -> Void] = [
      { window.hidden = $0 }, { window.minimized = $0 }, { window.fixed = $0 },
      { window.collectionBehavior = $0 ? .fullScreenNone : [] },
    ]
    for refuse in refusals {
      refuse(true)
      press("enter", toggles: 2)
      refuse(false)
    }
    press("enter", toggles: 3)
  }
}
