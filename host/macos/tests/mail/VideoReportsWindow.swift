import AVKit

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong session owner")
    }
    let paused = SceneVideoView(nodeId: 0)
    func load(_ path: String) -> AVPlayerItem {
      paused.configure(source: "https://media.invalid/\(path).mp4", flags: 1, fit: 0, label: "")
      return paused.player!.currentItem!
    }
    let first = load("が")
    let second = load("か\u{3099}")
    let url = (second.asset as! AVURLAsset).url.absoluteString
    precondition(first !== second && url.hasSuffix("/%E3%81%8B%E3%82%99.mp4"), url)
    precondition(load("か\u{3099}") === second)
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func log() -> [String] {
      let text = find("log").flatMap { host.snapshot?.text($0) } ?? ""
      return text.split(separator: " ").map(String.init)
    }
    func run(_ seconds: Double) {
      let end = Date().addingTimeInterval(seconds)
      while Date() < end {
        window.layoutIfNeeded()
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
      }
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError("waiting for \(label): \(log())") }
        run(0.01)
      }
    }
    /// The host shows each press before the next one. It would skip two that cancel out.
    func press(_ name: String) {
      until("the button \(name)") { find(name) != nil }
      guard host.performAccessiblePress(find(name)!) else { fatalError("press \(name) refused") }
      run(0.2)
    }
    /// The events of one step. Nothing may follow them.
    func expect(_ events: [String], _ what: String) {
      until(what) { log().count >= events.count }
      run(0.4)
      guard log() == events else { fatalError("\(what): \(log())") }
      clear()
    }
    /// A video that plays reports its next time soon after.
    func clear() {
      let old = log().count
      press("clear")
      until("a cleared log") { old == 0 || log().count < old }
    }
    func player() -> AVPlayer { (host.views[find("clip")!] as! SceneVideoView).player! }
    func isTime(_ word: String) -> Bool { Double(word) != nil || word.hasPrefix("from:") }

    let video = SceneVideoView(nodeId: 0)
    var moves: [Double] = []
    VideoReports.attach(video) { [weak video] event, _, _ in
      if event == .seeked, let player = video?.player {
        precondition(player.currentItem?.status == .readyToPlay)
        moves.append(player.currentTime().seconds)
      }
    }
    func configure(_ position: Float, loop: Bool = false, path: String = "assets/clip.mp4") {
      video.configure(
        source: path, flags: loop ? 23 : 21, fit: 0, label: "", position: position)
    }
    func decode() {
      let output = AVPlayerItemVideoOutput(pixelBufferAttributes: nil)
      output.suppressesPlayerRendering = true
      video.player!.currentItem!.add(output)
    }
    configure(0)
    decode()
    precondition(video.resumeAt == nil)
    until("a loaded clip") { video.player?.currentItem?.status == .readyToPlay }
    configure(2)
    until("a changed currentTime") { moves == [2] }
    video.seek(to: 5)
    configure(2, loop: true)
    configure(2)
    decode()
    until("a move across loop changes") { moves == [2, 5] }
    video.seek(to: 6)
    configure(0, path: "assets/clip.mov")
    precondition(video.resumeAt == nil)
    until("a new source") { video.player?.currentItem?.status == .readyToPlay }
    precondition(moves == [2, 5])
    configure(3)
    decode()
    until("an initial currentTime after replacing the source") { moves == [2, 5, 3] }
    // A tick can arrive between a request to play and the change to playing.
    let clock = StartingPlayer()
    clock.sample = video.player!.currentItem
    let ticking = SceneVideoView(nodeId: 0)
    var events: [SceneNativeEvent] = []
    VideoReports.attach(ticking) { event, _, _ in
      if event == .play || event == .timeupdate { events.append(event) }
    }
    VideoReports.of(ticking)!.watch(clock, "clip", nil)
    clock.tick?(.zero)
    clock.started = true
    clock.tick?(.zero)
    until("play before the first tick") { events.count >= 2 }
    precondition(events == [.play, .timeupdate])
    ticking.stopPlayback()
    video.stopPlayback()

    expect(["length", "8"], "a loaded video")
    press("toggle")
    until("a video that plays") { log().count > 3 }
    guard log().prefix(2) == ["play", "from:0"], log().dropFirst().allSatisfy(isTime) else {
      fatalError("a start: \(log())")
    }
    // The person pauses with the system controls, which change the player itself. A stopped player
    // can correct its time once more.
    player().pause()
    until("a pause") { log().contains("pause") }
    guard isTime(log().prefix { $0 != "pause" }.last!) else {
      fatalError("no time before a pause: \(log())")
    }
    run(0.4)
    press("toggle")
    clear()

    // The speed menu changes a stopped video without starting it.
    let clip = host.views[find("clip")!] as! SceneVideoView
    let transport = clip.controls as! AVPlayerView
    for rate: Float in [1.5, 1] {
      transport.selectSpeed(transport.speeds.first { $0.rate == rate }!)
      expect(["x\(rate == 1 ? "1" : "1.5")"], "the speed \(rate)")
      guard player().rate == 0, player().defaultRate == rate else { fatalError("speed \(rate)") }
    }

    // The offscreen window cannot present a paused frame to complete a seek.
    let output = AVPlayerItemVideoOutput(pixelBufferAttributes: nil)
    output.suppressesPlayerRendering = true
    player().currentItem!.add(output)
    for _ in 0..<2 {
      press("last")
      expect(["7.7", "seeked"], "a move of a paused video")
    }
    press("toggle")
    until("the end") { log().contains("ended") }
    run(0.4)
    guard log().first == "play", !log().contains("pause"), log().suffix(2) == ["8", "ended"] else {
      fatalError("the end: \(log())")
    }

    // A new `loop` keeps the video going, and a looping video has no end.
    press("toggle")
    press("toggle")
    until("a second start") { log().last(where: { !isTime($0) }) == "play" }
    clear()
    press("loop")
    press("last")
    until("a second pass") {
      let times = log().compactMap(Double.init)
      return times.contains { $0 > 7 } && times.last! < 2
    }
    guard log().filter({ !isTime($0) }) == ["seeked"] else { fatalError("a new loop: \(log())") }
    press("toggle")
    until("a pause of a looping video") { log().contains("pause") }
    run(0.4)
    clear()

    // The looper fails before the player has an item.
    for loops in [true, false] {
      for (film, what) in [
        (1, "a saved video that is missing"), (2, "a broken video"), (3, "a name without a file"),
      ] {
        press("next")
        expect(["error"], "\(what), loop \(loops)")
        press("loop")
        press("loop")
        run(0.4)
        guard log().isEmpty else { fatalError("\(what) \(film) failed twice: \(log())") }
      }
      if loops {
        press("rewind")
        expect(["length", "8"], "a video after a broken one")
        precondition(player().defaultRate == 1.25)
        press("loop")
      }
    }
    host.teardownForTermination()
    print("Checked the playback of a video, its moves, its end, its loops and its failures")
  }
}

private final class StartingPlayer: AVPlayer, @unchecked Sendable {
  var sample: AVPlayerItem?
  var started = false
  var tick: (@Sendable (CMTime) -> Void)?
  override var currentItem: AVPlayerItem? { sample }
  override var timeControlStatus: AVPlayer.TimeControlStatus {
    started ? .playing : .waitingToPlayAtSpecifiedRate
  }
  override var rate: Float {
    get { 1 }
    set {}
  }
  override func addPeriodicTimeObserver(
    forInterval interval: CMTime, queue: DispatchQueue?,
    using block: @escaping @Sendable (CMTime) -> Void
  ) -> Any {
    tick = block
    return self
  }
  override func removeTimeObserver(_ observer: Any) { tick = nil }
}
