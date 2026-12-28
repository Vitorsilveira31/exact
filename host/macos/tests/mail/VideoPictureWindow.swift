import AVKit

extension ExactMacAppDelegate {
  /// The system closes a floating video only on an unlocked screen, for a window that has been shown.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong session owner")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func log() -> String { find("log").flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: @autoclosure () -> String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        window.layoutIfNeeded()
        if Date() > deadline { fatalError("waiting for \(label()), log\(log())") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
      }
    }
    func press(_ name: String) {
      until("the button \(name)") { find(name) != nil }
      guard host.performAccessiblePress(find(name)!) else { fatalError("press \(name) refused") }
    }
    // A process of the system draws the window.
    func floats() -> Bool {
      let all = CGWindowListCopyWindowInfo(.optionOnScreenOnly, kCGNullWindowID) as? [[String: Any]]
      return all?.contains { $0[kCGWindowOwnerName as String] as? String == "Picture in Picture" }
        == true
    }
    func film() -> SceneVideoView {
      until("a film that plays") {
        let player = find("clip").flatMap { host.views[$0] as? SceneVideoView }?.player
        return player?.currentItem?.status == .readyToPlay && player?.rate != 0
      }
      return host.views[find("clip")!] as! SceneVideoView
    }
    func open() -> SceneVideoView {
      press("film")
      return film()
    }
    func close(_ button: String, _ events: String) {
      press(button)
      until("a closed window after \(button)") { !floats() && log() == events }
    }

    var view = open()
    guard find("can") != nil else { fatalError("the page offers no floating window") }
    press("float")
    until("a window") { floats() && log() == " enter" }
    close("stop", " enter leave")
    guard view.player?.rate != 0 else { fatalError("the film stopped with its window") }

    // The controls leave the page while the app's window shows the picture.
    press("controls")
    until("controls") { view.controls != nil }
    press("float")
    until("a window without controls") { floats() && view.controls == nil }
    close("stop", " enter leave enter leave")
    until("controls after the window") { view.controls != nil }

    let button = Selector(("pictureInPictureButtonTapped:"))
    let events = " enter leave enter leave enter leave"
    view.controls!.perform(button, with: nil)
    until("AVKit's window") { floats() && log() == " enter leave enter leave enter" }
    view.controls!.perform(button, with: nil)
    until("a window closed by its own controls") { !floats() && log() == events }
    view.controls!.perform(button, with: nil)
    until("AVKit's second window") { floats() && log() == events + " enter" }
    close("forbid", events + " enter leave")
    press("float")
    until("a refusal") { log() == events + " enter leave InvalidStateError" }
    press("remove")
    until("no film") { find("clip") == nil }
    press("remove")
    press("forbid")
    press("controls")
    view = film()

    // A covered page keeps its window, whose return button brings the page back.
    let before = log()
    press("float")
    until("a window before the notes") { floats() && log() == before + " enter" }
    press("cover")
    until("the notes") { find("notes-stop") != nil && view.isHiddenOrHasHiddenAncestor }
    guard floats() else { fatalError("the window closed with a covered page") }
    var restored: Bool?
    VideoPicture.of(view)!.restore { restored = $0 }
    until("the film's page") { find("notes-stop") == nil && !view.isHiddenOrHasHiddenAncestor }
    guard restored == true, floats() else { fatalError("the return closed the window itself") }
    press("cover")
    until("the notes again") { find("notes-stop") != nil }
    press("notes-stop")
    until("a window closed from the notes") { !floats() }
    guard view.player?.rate != 0 else { fatalError("the film stopped behind the notes") }
    guard host.performNavigationBack() else { fatalError("no way back") }
    until("both events") { log() == before + " enter leave" }

    // The system closes a window when another one opens.
    press("float")
    until("a window before another") { floats() && log() == before + " enter leave enter" }
    let other = AVPlayerLayer(player: view.player)
    other.frame = window.contentView!.bounds
    window.contentView!.layer!.addSublayer(other)
    let second = AVPictureInPictureController(playerLayer: other)!
    until("another window") { second.isPictureInPicturePossible }
    second.startPictureInPicture()
    until("a window that the system closed") { log() == before + " enter leave enter leave" }
    second.stopPictureInPicture()
    until("no window") { !floats() }
    other.removeFromSuperlayer()

    press("float")
    until("a window before the film leaves") {
      floats() && log() == before + " enter leave enter leave enter"
    }
    press("remove")
    until("no window for a removed film") { !floats() && view.player == nil }
    press("remove")

    // A page that leaves its stack keeps the window until someone closes it.
    view = film()
    press("float")
    until("a window before the page leaves") { floats() }
    guard host.performNavigationBack() else { fatalError("no way home") }
    until("home") { find("home-stop") != nil && find("clip") == nil }
    guard floats(), view.window == nil, view.player?.rate != 0 else {
      fatalError("the window left with its page")
    }
    press("home-stop")
    until("a window closed from home") { !floats() && view.player == nil }

    view = open()
    press("float")
    until("a window at shutdown") { floats() }
    host.teardownForTermination()
    until("no window after shutdown") { !floats() }
    print("Checked a floating video opened, closed, covered, removed and left behind")
  }
}
