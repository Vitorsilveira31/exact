import os

private func checkedCenter() -> MPNowPlayingInfoCenter {
  precondition(Thread.isMainThread, "Now Playing update off the main thread")
  return .default()
}

extension MPRemoteCommand {
  fileprivate func unregister(_ target: Any) {
    removeTarget(target)
    NotificationCenter.default.post(name: .init("unregistered"), object: self)
  }
}

extension AVAudioSession {
  fileprivate func recordActivation() throws {
    try setActive(true)
    NotificationCenter.default.post(name: .init("activated"), object: self)
  }
}

@MainActor private final class Activations: NSObject {
  var count = 0
  var removals = 0
  override init() {
    super.init()
    NotificationCenter.default.addObserver(
      self, selector: #selector(active), name: .init("activated"), object: nil)
    NotificationCenter.default.addObserver(
      self, selector: #selector(unregistered), name: .init("unregistered"), object: nil)
  }
  @objc private func unregistered() { removals += 1 }
  @objc private func active() { count += 1 }
}

extension SceneVideoView {
  fileprivate func checkVideo() {
    let parent = UIViewController()
    parent.view.addSubview(self)
    let activations = Activations()
    func set(_ flags: UInt32, volume: Float = 1) {
      configure(source: "clip.mp4", flags: flags | 16 | 32, fit: 0, label: "", volume: volume)
      ensurePlaybackAudioSessionIfAudible()
    }
    set(65)
    guard let player, let controller = parent.children.first as? AVPlayerViewController else {
      fatalError("no video controls")
    }
    func check(_ continues: Bool) {
      precondition(controller.player === player && self.player === player)
      precondition(!controller.updatesNowPlayingInfoCenter)
      precondition(
        player.audiovisualBackgroundPlaybackPolicy == (continues ? .continuesIfPossible : .pauses))
    }
    check(true)
    precondition(activations.count == 0 && !audioSessionActivated)
    set(64)
    precondition(activations.count == 1)
    set(65)
    let session = AVAudioSession.sharedInstance()
    try! session.setCategory(.playAndRecord)
    set(64)
    precondition(session.category == .playback, "Play left the recording category active")
    let commands = MPRemoteCommandCenter.shared()
    let info = MPNowPlayingInfoCenter.default()
    func title(_ value: String, volume: Float = 1) {
      configure(
        source: "clip.mp4\0\(value)\0Reader\0Book\0assets/cover.png", flags: 16 | 32 | 64 | 128,
        fit: 0, label: "", volume: volume)
      precondition(self.player === player)
      let shown = info.nowPlayingInfo
      precondition(shown?[MPMediaItemPropertyTitle] as? String == (volume > 0 ? value : nil))
      precondition(shown?[MPMediaItemPropertyArtist] as? String == (volume > 0 ? "Reader" : nil))
    }
    title("One")
    func cover() -> MPMediaItemArtwork? {
      info.nowPlayingInfo?[MPMediaItemPropertyArtwork] as? MPMediaItemArtwork
    }
    func load() {
      precondition(cover() == nil)
      let deadline = Date(timeIntervalSinceNow: 10)
      while cover() == nil {
        precondition(Date() < deadline, "no picture for the system controls")
        RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.02))
      }
    }
    load()
    let picture = cover()!
    precondition(picture.bounds.size == CGSize(width: 1024, height: 512), "\(picture.bounds)")
    // The system reads it on another queue.
    let drawn = DispatchQueue.global().sync { picture.image(at: CGSize(width: 64, height: 32)) }
    precondition(drawn != nil)
    set(64)
    title("One")
    precondition(cover() == nil, "the player kept its picture without metadata")
    precondition(story.performCommand(commands.pauseCommand) == .success)
    title("Two")
    precondition(player.rate == 0)
    NotificationCenter.default.post(name: AVAudioSession.interruptionNotification, object: session)
    precondition(!audioSessionActivated)
    try! session.setCategory(.playAndRecord)
    precondition(story.performCommand(commands.playCommand) == .success)
    precondition(player.rate == 1 && session.category == .playback)
    set(65)
    precondition(player.rate == 0 && story.performCommand(commands.playCommand) == .success)
    set(65)
    precondition(player.rate == 1)
    let sound = SceneAudioView()
    sound.startStory()
    precondition(story.performCommand(commands.pauseCommand) == .noActionableNowPlayingItem)
    set(64)
    precondition(info.nowPlayingInfo?[MPMediaItemPropertyTitle] as? String == "Sound")
    precondition(cover() == nil)
    sound.audio.checkCommands()
    sound.stop()
    precondition(info.nowPlayingInfo == nil)
    set(0)
    check(false)
    set(64 | 4)
    check(false)
    set(64, volume: 0)
    check(false)
    set(64)
    check(true)
    title("Three")
    load()
    title("Three", volume: 0)
    title("Three")
    precondition(cover() == nil, "the player kept its picture without the controls")
    configure(source: "clip.mp4", flags: 16 | 64, fit: 0, label: "")
    precondition(controls == nil)
    player.pause()
    NotificationCenter.default.post(
      name: UIApplication.willEnterForegroundNotification, object: nil)
    precondition(player.rate == 0)
    resetRecycledVideo()
    precondition(player.currentItem == nil && player.rate == 0)
    set(65)
    guard let transport = self.player, let controls = self.controls as? AVPlayerViewController
    else { fatalError() }
    func wait(_ condition: () -> Bool) {
      let deadline = Date(timeIntervalSinceNow: 5)
      while !condition() {
        precondition(Date() < deadline)
        RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.02))
      }
    }
    let before = activations.count
    transport.play()
    wait { activations.count > before }
    transport.isMuted = true
    wait { transport.audiovisualBackgroundPlaybackPolicy == .pauses }
    transport.volume = 0
    transport.isMuted = false
    set(64)
    precondition(transport.audiovisualBackgroundPlaybackPolicy == .pauses)
    transport.volume = 1
    wait { transport.audiovisualBackgroundPlaybackPolicy == .continuesIfPossible }
    precondition(!controls.updatesNowPlayingInfoCenter)
    precondition(transport.rate == 1)
    continuesInBackground = false
    precondition(updatePolicy(transport, in: .background) && transport.rate == 0)
    resetRecycledVideo()
    for flags: UInt32 in [64, 0] {
      set(flags)
      guard let clip = self.player else { fatalError() }
      precondition(clip.rate == 1)
      if flags == 0 { precondition(clip.audiovisualBackgroundPlaybackPolicy == .pauses) }
      NotificationCenter.default.post(
        name: UIApplication.didEnterBackgroundNotification, object: nil)
      precondition(clip.rate == (flags == 64 ? 1 : 0))
      NotificationCenter.default.post(
        name: UIApplication.willEnterForegroundNotification, object: nil)
      resetRecycledVideo()
    }
  }
}

extension SceneAudioView {
  fileprivate func startStory() {
    resume()
    audio.configure(source: "clip.mp4\0Sound\0\0\0", flags: 128, volume: 1, rate: 1.5)
  }

  fileprivate func checkAudio() {
    let home = Notification(name: UIScene.didEnterBackgroundNotification)
    let activations = Activations()
    func set(_ flags: UInt32, volume: Float = 1) {
      audio.configure(source: "clip.mp4", flags: flags, volume: volume, rate: 1)
    }
    resume()
    set(4)
    precondition(activations.count == 0)
    set(0)
    precondition(activations.count == 1)
    guard let player = audio.player else { fatalError("no audio") }
    suspend(home)
    precondition(player.rate == 1)
    player.pause()
    resume()
    precondition(player.rate == 0)
    for (flags, volume) in [(UInt32(1), Float(1)), (4, 1), (0, 0)] {
      set(1)
      set(flags, volume: volume)
      suspend(home)
      precondition(player.rate == 0)
      resume()
      set(0)
      suspend(home)
      precondition(player.rate == 1)
      set(flags, volume: volume)
      set(0)
      precondition(player.rate == 0)
      resume()
      precondition(player.rate == 1)
    }
    suspend(home)
    audio.configure(source: "./clip.mp4", flags: 0, volume: 1, rate: 1)
    guard let next = audio.player else { fatalError() }
    precondition(player.currentItem == nil && next.rate == 0)
    resume()
    precondition(next.rate == 1)
    next.pause()
    set(0)
    guard let last = audio.player else { fatalError() }
    precondition(last !== next && last.rate == 0, "a new source ended a system pause")
    set(1)
    set(0)
    precondition(last.rate == 1)
    suspend(Notification(name: UIScene.didDisconnectNotification))
    precondition(last.rate == 0)
    stop()
    resume()
    precondition(last.currentItem == nil && last.rate == 0)
  }
}

/// AVFoundation can change the length of a ready item without changing its status.
private final class LiveLesson: AVPlayerItem, @unchecked Sendable {
  private let length = OSAllocatedUnfairLock(initialState: CMTime.indefinite)
  override var duration: CMTime { length.withLock { $0 } }

  func publish(_ seconds: Int64) {
    willChangeValue(forKey: "duration")
    length.withLock { $0 = CMTime(value: seconds, timescale: 1) }
    didChangeValue(forKey: "duration")
  }
}

extension AudioPlayer {
  fileprivate func checkDuration(_ clip: URL) {
    let item = LiveLesson(url: clip)
    var events: [Double] = []
    var playing = false
    report = { event, seconds, _ in
      if event == .durationchange { events.append(seconds) }
      if event == .playing { playing = true }
    }
    resume()
    install(item)
    story.allowSeeking(true) { _, _ in preconditionFailure("sought in a live lesson") }
    play()
    wait("lesson never played") { playing }
    let commands = MPRemoteCommandCenter.shared()
    precondition(!item.seekableTimeRanges.isEmpty)
    precondition(story.performCommand(commands.skipBackwardCommand, seconds: 15) == .commandFailed)
    precondition(story.performCommand(commands.pauseCommand) == .success)
    let info = MPNowPlayingInfoCenter.default()
    func shown() -> Double? { info.nowPlayingInfo?[MPMediaItemPropertyPlaybackDuration] as? Double }
    precondition(item.status == .readyToPlay && events.isEmpty && shown() == nil)

    // Drain the observer and the report it posts on the next main turn.
    func drain() {
      var done = false
      DispatchQueue.main.async { DispatchQueue.main.async { done = true } }
      wait("pending duration report") { done }
    }
    drain()
    item.publish(12)
    drain()
    precondition(
      events == [12] && shown() == 12 && player?.rate == 0,
      "duration: \(events), \(String(describing: shown()))")
    item.publish(12)
    drain()
    item.publish(13)
    drain()
    item.publish(14)
    stop()
    drain()
    precondition(events == [12, 13] && info.nowPlayingInfo == nil, "duration: \(events)")
  }

  fileprivate func checkRemoteSeek() {
    let commands = MPRemoteCommandCenter.shared()
    let info = MPNowPlayingInfoCenter.default()
    func intervals(_ expected: [NSNumber]) {
      for command in [commands.skipBackwardCommand, commands.skipForwardCommand] {
        precondition(command.preferredIntervals == expected, "\(command.preferredIntervals)")
      }
    }
    var ticks: [Double] = []
    report = { event, seconds, _ in
      if event == .timeupdate { ticks.append(seconds) }
    }
    resume()
    func chapter(_ position: Float) {
      configure(source: "chapter.wav", flags: 0, volume: 1, rate: 1.25, position: position)
      wait("no chapter") { self.playback == .playing && self.goal == nil }
    }
    chapter(75)
    guard let player else { fatalError() }
    intervals([15])
    let targets = Activations()
    chapter(-1)
    precondition(targets.removals == 3)
    precondition(story.performCommand(commands.skipBackwardCommand, seconds: 15) == .commandFailed)
    intervals([])
    chapter(75)
    intervals([15])
    suspend(playingOn: true)
    precondition(story.performCommand(commands.pauseCommand) == .success)
    wait("no pause") { self.held }
    // A seek completion must publish the position even if no jump notification arrives.
    NotificationCenter.default.removeObserver(
      story, name: AVPlayerItem.timeJumpedNotification, object: nil)
    func move(_ command: MPRemoteCommand, _ seconds: Double, _ expected: Double, rate: Float = 0) {
      ticks = []
      precondition(story.performCommand(command, seconds: seconds) == .success)
      let tolerance = rate == 0 ? 0.01 : 0.5
      wait("seek to \(expected) did not finish") { self.goal == nil }
      let landed = player.currentTime().seconds
      precondition(player.rate == rate && abs(landed - expected) < tolerance, "landed at \(landed)")
      if ended {
        precondition(info.nowPlayingInfo == nil)
      } else {
        let shown = info.nowPlayingInfo?[MPNowPlayingInfoPropertyElapsedPlaybackTime] as? Double
        precondition(abs((shown ?? -1) - expected) < tolerance, "Now Playing at \(shown ?? -1)")
      }
      wait("no tick at \(expected)") { ticks.contains { abs($0 - expected) < tolerance } }
    }
    move(commands.changePlaybackPositionCommand, 75, 75)
    move(commands.skipBackwardCommand, 15, 60)
    move(commands.skipForwardCommand, 7, 67)
    move(commands.skipBackwardCommand, 90, 0)
    move(commands.changePlaybackPositionCommand, 30, 30)
    resume()
    let session = AVAudioSession.sharedInstance()
    precondition(
      session.routeSharingPolicy == .longFormAudio, "chapter did not select long-form audio")
    precondition(player.rate == 0 && story.performCommand(commands.playCommand) == .success)
    precondition(
      session.routeSharingPolicy == .longFormAudio, "remote Play changed the audio route")
    wait("no playback after the scrub") { self.playback == .playing }
    precondition(player.rate == 1.25)
    move(commands.changePlaybackPositionCommand, 90, 90, rate: 1.25)
    move(commands.skipForwardCommand, 45, 120)
    precondition(ended)
    configure(source: "chapter.wav", flags: 1, volume: 1, rate: 1.25, position: 75)
    chapter(75)
    let before = targets.removals
    let other = SceneAudioView()
    other.startStory()
    precondition(targets.removals == before + 6)
    intervals([])
    precondition(
      story.performCommand(commands.skipBackwardCommand, seconds: 15) == .noActionableNowPlayingItem
    )
    precondition(
      other.audio.story.performCommand(commands.skipForwardCommand, seconds: 15) == .commandFailed)
    other.stop()
    stop()
  }

  fileprivate func checkPausedSeek() {
    let commands = MPRemoteCommandCenter.shared()
    precondition(story.performCommand(commands.pauseCommand) == .success)
    seek(to: 3600)
    let deadline = Date(timeIntervalSinceNow: 10)
    while goal != nil {
      precondition(Date() < deadline)
      RunLoop.main.run(mode: .default, before: deadline)
    }
    precondition(ended)
    precondition(
      MPNowPlayingInfoCenter.default().nowPlayingInfo == nil, "finished audio kept its title")
    precondition(story.performCommand(commands.playCommand) == .noActionableNowPlayingItem)
  }

  fileprivate func checkCommands() {
    let commands = MPRemoteCommandCenter.shared()
    suspend(playingOn: true)
    precondition(story.performCommand(commands.pauseCommand) == .success)
    resume()
    guard let player else { fatalError() }
    precondition(player.rate == 0)
    let session = AVAudioSession.sharedInstance()
    try! session.setCategory(.playAndRecord, mode: .voiceChat)
    precondition(story.performCommand(commands.playCommand) == .success)
    precondition(
      session.category == .playAndRecord && session.mode == .voiceChat,
      "Remote Play replaced a call's session")
    try! session.setCategory(.soloAmbient, mode: .default)
    precondition(player.rate == 1.5)
    func set(_ flags: UInt32) {
      configure(source: "clip.mp4", flags: flags, volume: 1, rate: 1.5)
    }
    set(1)
    precondition(player.rate == 0)
    precondition(story.performCommand(commands.playCommand) == .success, "audio lost Play")
    set(1)
    precondition(player.rate == 1.5)
    set(2)
    precondition(story.performCommand(commands.pauseCommand) == .success)
    let item = player.currentItem!
    let done = DispatchGroup()
    done.enter()
    DispatchQueue.global().async {
      NotificationCenter.default.post(name: AVPlayerItem.timeJumpedNotification, object: item)
      NotificationCenter.default.post(name: AVPlayerItem.didPlayToEndTimeNotification, object: item)
      DispatchQueue.main.async { done.leave() }
    }
    let deadline = Date(timeIntervalSinceNow: 10)
    while done.wait(timeout: .now()) == .timedOut {
      precondition(Date() < deadline)
      RunLoop.main.run(mode: .default, before: deadline)
    }
    precondition(player.rate == 0, "a late loop completion undid Pause")
    precondition(story.performCommand(commands.playCommand) == .success, "loop lost Play")
    set(0)
    NotificationCenter.default.post(name: AVPlayerItem.didPlayToEndTimeNotification, object: item)
    precondition(story.performCommand(commands.playCommand) == .noActionableNowPlayingItem)
  }
}

/// Serves a cover, a file over the limit and an answer that never ends.
private final class PictureServer: URLProtocol, @unchecked Sendable {
  static let begun = DispatchSemaphore(value: 0)
  static let stopped = ["large": DispatchSemaphore(value: 0), "old": DispatchSemaphore(value: 0)]
  private var path: String { request.url!.lastPathComponent }

  override class func canInit(with request: URLRequest) -> Bool {
    request.url?.host() == "picture.test"
  }
  override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }
  override func startLoading() {
    let name = path == "retry" || path == "old" ? path + ".png" : "cover.png"
    let file = Bundle.main.bundleURL.appendingPathComponent("assets/" + name)
    let missing = !FileManager.default.fileExists(atPath: file.path)
    let answer = HTTPURLResponse(
      url: request.url!, statusCode: missing || path == "error" ? 503 : 200, httpVersion: nil,
      headerFields: nil)!
    client!.urlProtocol(self, didReceive: answer, cacheStoragePolicy: .notAllowed)
    if missing {
      client!.urlProtocolDidFinishLoading(self)
    } else if path == "が" || path == "retry" || path == "error" {
      client!.urlProtocol(self, didLoad: try! Data(contentsOf: file))
      client!.urlProtocolDidFinishLoading(self)
    } else if path == "large" {
      client!.urlProtocol(self, didLoad: Data(count: 16 * 1024 * 1024 + 1))
    } else {
      Self.begun.signal()
    }
  }
  override func stopLoading() { Self.stopped[path]?.signal() }
}

@MainActor private func wait(_ label: String, _ done: () -> Bool) {
  let deadline = Date(timeIntervalSinceNow: 60)
  while !done() {
    precondition(Date() < deadline, label)
    RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.02))
  }
}

extension NowPlayingArtwork {
  fileprivate var request: Task<Void, Never>? { loading }

  fileprivate func finishRequest() {
    guard let loading else { return }
    var done = false
    Task {
      await loading.value
      done = true
    }
    wait("cover request") { done }
  }
}

extension StoryPlayback {
  fileprivate func checkCoverRetry(_ assets: URL) throws {
    let player = AVPlayer(url: assets.appendingPathComponent("chapter.wav"))
    let item = player.currentItem
    let commands = MPRemoteCommandCenter.shared()
    let info = MPNowPlayingInfoCenter.default()
    func cover() -> MPMediaItemArtwork? {
      info.nowPlayingInfo?[MPMediaItemPropertyArtwork] as? MPMediaItemArtwork
    }
    func show(_ path: String) {
      _ = source("chapter.wav\0Story\0\0\0https://picture.test/\(path)", 128)
      follow(player)
    }
    player.play()
    defer {
      player.pause()
      follow(nil)
    }
    show("retry")
    artwork.finishRequest()
    precondition(cover() == nil)
    try FileManager.default.copyItem(
      at: assets.appendingPathComponent("cover.png"), to: assets.appendingPathComponent("retry.png")
    )
    let first = artwork.request
    show("retry")
    precondition(performCommand(commands.pauseCommand) == .success)
    precondition(artwork.request == first, "a metadata update or Pause retried the cover")
    precondition(performCommand(commands.playCommand) == .success)
    artwork.finishRequest()
    precondition(cover() != nil && player.currentItem === item, "Play did not restore the cover")
    precondition(performCommand(commands.pauseCommand) == .success)
    precondition(performCommand(commands.playCommand) == .success)
    precondition(cover() != nil && artwork.request == nil, "Play reloaded a good cover")
    show("error")
    artwork.finishRequest()
    precondition(cover() == nil, "a 503 supplied the cover")
  }
}

@MainActor private func checkRemoteArtwork(_ assets: URL) throws {
  URLProtocol.registerClass(PictureServer.self)
  defer { URLProtocol.unregisterClass(PictureServer.self) }
  try StoryPlayback().checkCoverRetry(assets)
  let artwork = NowPlayingArtwork()
  var loaded = 0
  func at(_ path: String, retry: Bool = false) -> MPMediaItemArtwork? {
    artwork.at("https://picture.test/\(path)", retry: retry) { loaded += 1 }
  }
  precondition(at("が") == nil)
  wait("no picture from the network") { loaded == 1 }
  precondition(at("が")?.bounds.size == CGSize(width: 1024, height: 512))
  precondition(at("か\u{3099}") == nil, "the cover belongs to another URL")
  wait("no picture for the second spelling") { loaded == 2 }
  precondition(at("か\u{3099}") != nil)
  precondition(at("large") == nil)
  func stopped(_ path: String) -> Bool {
    PictureServer.stopped[path]!.wait(timeout: .now()) == .success
  }
  wait("a file over the limit goes on") { stopped("large") }
  precondition(at("old") == nil)
  artwork.finishRequest()
  try FileManager.default.copyItem(
    at: assets.appendingPathComponent("cover.png"), to: assets.appendingPathComponent("old.png"))
  precondition(at("old", retry: true) == nil)
  wait("no retry") { PictureServer.begun.wait(timeout: .now()) == .success }
  let retry = artwork.request
  precondition(at("old", retry: true) == nil && artwork.request == retry)
  precondition(at("が") == nil)
  wait("the old picture goes on loading") { stopped("old") }
  wait("no cover for the next chapter") { loaded == 3 }
  precondition(at("が") != nil && retry?.isCancelled == true)
  precondition(artwork.at("") {} == nil)
}

@MainActor private func checkSourcePaths() {
  let audio = AudioPlayer()
  let video = SceneVideoView(frame: .zero)
  func load(_ path: String) -> [AVPlayerItem] {
    let base = "https://media.invalid/\(path)"
    audio.configure(source: base + ".mp3", flags: 1, volume: 1, rate: 1)
    video.configure(source: base + ".mp4", flags: 1, fit: 0, label: "")
    return [audio.player!.currentItem!, video.player!.currentItem!]
  }
  let first = load("が")
  let second = load("か\u{3099}")
  let same = load("か\u{3099}")
  for i in second.indices {
    let url = (second[i].asset as! AVURLAsset).url.absoluteString
    precondition(first[i] !== second[i] && url.contains("/%E3%81%8B%E3%82%99."), url)
    precondition(same[i] === second[i])
  }
}

extension AudioPlayer {
  private func line(_ start: Double, _ end: Double, paused: Bool = false, loop: Bool = false) {
    let fields = [start, end].map { String($0.bitPattern, radix: 16) }
    let raw = (["chapter.wav", "Lesson", "", "", ""] + fields).joined(separator: "\0")
    let flags: UInt32 = 1024 | 128 | (paused ? 1 : 0) | (loop ? 2 : 0)
    configure(source: raw, flags: flags, volume: 1, rate: 0.5)
  }

  fileprivate func checkSentence() {
    var completions = 0
    var last = 0.0
    report = { event, seconds, source in
      precondition(source == "chapter.wav")
      if event == .ended { completions += 1 }
      if event == .timeupdate { last = seconds }
    }
    activate = { [unowned self] in
      precondition(self.goal == nil, "started before the sentence seek landed")
    }
    resume()
    line(12.4, 13.05)
    wait("first sentence") { last >= 12.4 }
    let old = player!.currentItem!
    precondition(old.forwardPlaybackEndTime.seconds == 13.05)
    wait("exclusive sentence end") { completions == 1 }
    precondition(abs(last - 13.05) < 0.01 && player!.rate == 0)
    let commands = MPRemoteCommandCenter.shared()
    precondition(story.performCommand(commands.playCommand) == .noActionableNowPlayingItem)
    line(12.4, 13.05, paused: true)
    line(12.4, 13.05)
    seek(to: 12.4)
    wait("replay from sentence start") { playback == .playing && last >= 12.4 && last < 13.05 }
    precondition(player!.currentItem === old)
    seek(to: 12.4)
    seek(to: 12.4)
    line(14, 14.6)
    NotificationCenter.default.post(name: AVPlayerItem.didPlayToEndTimeNotification, object: old)
    suspend(playingOn: true)
    wait("sentence ended in background") { completions > 1 }
    precondition(phase == .background && player!.rate == 0 && completions == 2)
    precondition(abs(last - 14.6) < 0.01, "stopped at \(last)")
    line(15, 15.25)
    precondition(phase == .background, "the next sentence lost background playback")
    wait("next sentence in background") { completions == 3 }
    precondition(abs(last - 15.25) < 0.01)
    suspend(playingOn: false)
    line(16, 16.5)
    wait("suspended replacement") { goal == nil }
    precondition(phase == .suspended && player!.rate == 0)
    resume()
    wait("resumed replacement") { playback == .playing }
    seek(to: 90)
    wait("seek to sentence end") { completions == 4 }
    precondition(abs(last - 16.5) < 0.01 && player!.rate == 0)
    activate = nil
    last = 0
    configure(source: "chapter.wav", flags: 0, volume: 1, rate: 1, position: 16.4)
    wait("whole lesson") { last > 16.5 }
    precondition(completions == 4 && !player!.currentItem!.forwardPlaybackEndTime.isValid)
    stop()
  }

  fileprivate func checkSentenceLoop() {
    var errors = 0
    var repeats = 0
    var last = 0.0
    var runs: [Double] = []
    report = { event, seconds, source in
      precondition(source == "chapter.wav", "\(event) for \(source)")
      if event == .playing { runs.append(seconds) }
      precondition(event != .ended, "loop sent ended")
      if event == .mediaerror { errors += 1 }
      if event == .timeupdate {
        precondition((12..<12.51).contains(seconds), "outside the sentence at \(seconds)")
        if last - seconds > 0.1 { repeats += 1 }
        last = seconds
      }
    }
    resume()
    line(12, 12.5, paused: true, loop: true)
    wait("paused at start") { goal == nil }
    for (target, expected) in [(90.0, 12.5), (0.0, 12.0)] {
      seek(to: target)
      wait("clamped seek") { goal == nil && last == expected }
      precondition(player!.currentTime().seconds == expected && player!.rate == 0)
    }
    repeats = 0
    line(12, 12.5, loop: true)
    suspend(playingOn: true)
    let targets = Activations()
    activate = { [unowned self] in
      precondition(self.goal == nil, "started before the loop seek landed")
    }
    wait("two repeats") { repeats >= 2 && runs.count >= 3 }
    precondition(runs.allSatisfy { $0 < 12.25 }, "each repeat runs from the start: \(runs)")
    precondition(targets.removals == 0, "loop dropped Now Playing")
    let commands = MPRemoteCommandCenter.shared()
    precondition(story.performCommand(commands.pauseCommand) == .success)
    wait("system pause") { held }
    precondition(story.performCommand(commands.playCommand) == .success)
    wait("system play") { !held }
    precondition(story.performCommand(commands.pauseCommand) == .success)
    wait("second system pause") { held }
    resume()
    line(12, 12)
    wait("empty range") { errors == 1 }
    line(12, 11)
    wait("reversed range") { errors == 2 }
    line(-1, 12)
    wait("negative start") { errors == 3 }
    precondition(player == nil)
    line(12, 12.5)
    wait("corrected range") { goal == nil }
    precondition(held && player!.rate == 0, "a correction ended a system pause")
    stop()
  }
}

@main
struct BackgroundPlayback {
  @MainActor static func main() throws {
    let assets = Bundle.main.bundleURL.appendingPathComponent("assets")
    try FileManager.default.createDirectory(at: assets, withIntermediateDirectories: true)
    try Data(CLIP_BYTES).write(to: assets.appendingPathComponent("clip.mp4"))
    let format = UIGraphicsImageRendererFormat()
    format.scale = 1
    let large = UIGraphicsImageRenderer(size: CGSize(width: 2000, height: 1000), format: format)
    try large.pngData { $0.fill(CGRect(x: 0, y: 0, width: 2000, height: 1000)) }
      .write(to: assets.appendingPathComponent("cover.png"))
    AudioPlayer().checkDuration(assets.appendingPathComponent("clip.mp4"))
    checkSourcePaths()
    try silence(seconds: 120, at: assets.appendingPathComponent("chapter.wav"))
    AudioPlayer().checkSentence()
    AudioPlayer().checkSentenceLoop()
    try checkRemoteArtwork(assets)
    SceneVideoView(frame: .zero).checkVideo()
    let audio = SceneAudioView()
    audio.checkAudio()
    audio.startStory()
    audio.audio.checkPausedSeek()
    audio.stop()
    audio.audio.checkRemoteSeek()
    let targets = Activations()
    autoreleasepool {
      let view = SceneAudioView()
      view.startStory()
      precondition(MPNowPlayingInfoCenter.default().nowPlayingInfo != nil)
    }
    precondition(targets.removals == 3 && MPNowPlayingInfoCenter.default().nowPlayingInfo == nil)
    print("background playback passed")
  }
}
