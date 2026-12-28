import AVFoundation

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func id(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view() -> SceneAudioView? { id("audio").flatMap { host.views[$0] as? SceneAudioView } }
    func until(_ label: String, _ ready: () -> Bool) {
      let end = Date(timeIntervalSinceNow: 20)
      while !ready() {
        precondition(Date() < end, "waiting for \(label)")
        window.layoutIfNeeded()
        RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.05))
      }
    }
    func press(_ name: String) { precondition(host.performAccessiblePress(id(name)!)) }
    until("bundled tone") { view()?.audio.player?.currentItem?.status == .readyToPlay }
    let audio = view()!
    let first = audio.audio.player!
    precondition(first.isMuted && first.rate == 0)
    press("toggle")
    until("play at 1.25") { first.rate == 1.25 && first.currentTime().seconds > 0 }
    let cover = NSWindow(contentRect: window.frame, styleMask: [], backing: .buffered, defer: false)
    cover.isReleasedWhenClosed = false
    window.orderFront(nil)
    cover.order(.above, relativeTo: window.windowNumber)
    let start = first.currentTime().seconds
    until("timeupdate behind another window") {
      let text = id("time").flatMap { host.snapshot?.text($0) } ?? ""
      return (Double(text) ?? 0) / 10 > start && first.currentTime().seconds > start
    }
    cover.close()
    let parent = audio.superview!
    audio.removeFromSuperview()
    precondition(first.rate == 0)
    parent.addSubview(audio)
    precondition(first.rate == 1.25 && audio.audio.player === first)
    window.performClose(nil)
    precondition(keptWindow.active && !window.isVisible)
    let hidden = first.currentTime().seconds
    until("kept window") { first.currentTime().seconds > hidden && first.rate == 1.25 }
    showMacWindow(window)
    press("toggle")
    until("pause") { first.rate == 0 }
    press("next")
    until("saved chapter") {
      audio.audio.player !== first && audio.audio.player?.currentItem?.status == .readyToPlay
    }
    let second = audio.audio.player!
    precondition(first.currentItem == nil && second.rate == 0 && second.currentTime() == .zero)
    press("seek")
    until("seek while paused") { second.currentTime().seconds == 2 }
    precondition(second.rate == 0)
    press("toggle")
    until("resume") { second.rate == 1.25 && second.currentTime().seconds > 2 }
    second.pause()
    until("system pause") { host.views[id("toggle")!]?.accessibilityLabel() == "Play" }
    press("toggle")
    until("explicit Play") { second.rate == 1.25 }
    press("mount")
    until("removal") { view() == nil }
    precondition(second.currentItem == nil && audio.audio.player == nil)
    press("mount")
    until("remount") { view()?.audio.player?.rate == 1.25 }
    let last = view()!
    let closing = last.audio.player!
    window.close()
    until("window close") { last.audio.player == nil && closing.currentItem == nil }
  }
}
