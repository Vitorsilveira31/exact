import AVFoundation

/// Plays one source at a time. Its owner says when the app shows and hides.
@MainActor final class AudioPlayer {
  private let story = StoryPlayback()
  private(set) var player: AVPlayer?
  /// Called before the player makes a sound.
  var activate: (() -> Void)?
  /// Receives an event, its seconds and the source that it belongs to.
  var report: ((SceneNativeEvent, Double, String) -> Void)?
  private var center: [NSObjectProtocol] = []
  private var observers: [NSKeyValueObservation] = []
  private var ticker: Any?
  private var source = ""
  /// A retry at the same address also retires the previous load’s callbacks.
  private var load = 0
  private var paused = true
  private var looping = false
  private var ended = false
  private var length = 0.0
  /// The system stopped the player. Only a new Play starts it again.
  private var held = false
  /// The app has not heard of that stop yet.
  private var owesPause = false
  /// This player was told to run. A rate of zero then means that the system stopped it.
  private var started = false
  /// A stall and a visit to the background keep the same play interval.
  private enum Playback { case idle, starting, waiting, playing }
  private var playback = Playback.idle
  enum Phase { case suspended, foreground, background }
  private(set) var phase = Phase.suspended
  private var rate: Float = 1
  private var position: Float = -1
  private var partStart = CMTime.invalid
  private var hasPart: Bool { MediaPlayback.audioPart && partStart.isNumeric }
  /// The second to go to. It waits for the item to load and stays until the player is there.
  private var goal: Double?
  private var seeks = 0

  /// Pause until `resume`, or play on in the background. Neither is a stop for the app.
  func suspend(playingOn: Bool) {
    holdIfStopped()
    if playingOn, let player, Self.isAudible(player) {
      phase = .background
      return
    }
    phase = .suspended
    story.follow(nil)
    pause()
  }

  func resume() {
    let suspended = phase == .suspended
    phase = .foreground
    if suspended && !paused { play() }
  }

  private func play() {
    guard let player, !ended, !held, !isWaitingToSeek, !isWaitingToMeasure else { return }
    if Self.isAudible(player) { activate?() }
    player.rate = rate
    began()
    story.follow(player)
  }

  private func began() {
    (held, started) = (false, true)
    guard playback == .idle else { return }
    playback = .starting
    send(.play)
  }

  private func pause() {
    started = false
    player?.pause()
  }

  private static func isAudible(_ player: AVPlayer) -> Bool {
    !player.isMuted && player.volume > 0
  }

  /// A player without event handlers can fail without a status observer.
  private var needsRetry: Bool {
    guard let player else { return true }
    return player.status == .failed || player.currentItem?.status == .failed
  }

  func configure(
    source: String, flags: UInt32, volume: Float, rate: Float, position: Float = -1,
    bundle: URL = Bundle.main.bundleURL, mac: (String, String)? = nil
  ) {
    var raw = source
    var start = CMTime.invalid
    var end = CMTime.invalid
    if MediaPlayback.audioPart && flags & 1024 != 0 {
      let fields = raw.components(separatedBy: "\0")
      guard fields.count >= 3 else { return failed() }
      raw = fields.dropLast(2).joined(separator: "\0")
      let times = fields.suffix(2).map { UInt64($0, radix: 16).map(Double.init(bitPattern:)) }
      start = CMTime(seconds: times[0] ?? 0, preferredTimescale: 48_000)
      if let limit = times[1] { end = CMTime(seconds: limit, preferredTimescale: 48_000) }
      guard start.isNumeric, start >= .zero,
        times[1] == nil || (end.isNumeric && end > start)
      else {
        let stops = isStopped || owesPause
        unload()
        if stops { hold() }
        self.source = ""
        return send(.mediaerror, address: fields.first)
      }
    }
    let source = story.source(raw, flags)
    let (previousRate, previousPosition) = (self.rate, self.position)
    let wasPaused = paused
    let pressedPlay = wasPaused && flags & 1 == 0
    // A replacement owns a new item so a late end from the same URL cannot stop it.
    let item = player?.currentItem
    let replaced =
      MediaPlayback.audioPart && item != nil
      && (partStart != start || item?.forwardPlaybackEndTime != end)
    let newSource = !self.source.utf8.elementsEqual(source.utf8)
    let changed = replaced || newSource || (pressedPlay && needsRetry)
    let stops = changed && !pressedPlay && (isStopped || owesPause)
    if changed { unload() }
    self.source = source
    paused = flags & 1 != 0
    looping = flags & 2 != 0
    (self.rate, self.position) = (rate, position)
    if pressedPlay { (held, owesPause) = (false, false) }
    if stops { hold() }
    if changed && !source.isEmpty {
      guard let url = Self.url(source, bundle: bundle, mac: mac) else { return send(.mediaerror) }
      let next = AVPlayerItem(url: url)
      if MediaPlayback.audioPart {
        partStart = start
        if end.isNumeric { next.forwardPlaybackEndTime = end }
      }
      install(next)
    }
    guard let player else { return }
    if MediaPlayback.background && player.defaultRate != rate { player.defaultRate = rate }
    if MediaPlayback.remoteSeek, changed || (position >= 0) != (previousPosition >= 0) {
      story.allowSeeking(position >= 0) { [weak self] seconds, relative in
        guard let self, let player = self.player else { return }
        let base = relative ? (goal ?? player.currentTime().seconds) : 0
        seek(to: base + seconds)
      }
    }
    let muted = flags & 4 != 0
    let wasSilent = !Self.isAudible(player)
    if player.isMuted != muted { player.isMuted = muted }
    if player.volume != volume { player.volume = volume }
    let replay = pressedPlay && ended
    if replay { ended = false }
    if MediaPlayback.audioReports && position >= 0 && (changed || position != previousPosition) {
      seek(to: Double(position))
    } else if hasPart && (changed || replay) {
      seek(to: partStart.seconds)
    } else if replay {
      player.seek(to: .zero)
    }
    // The next sentence of a continuing lesson can play in the background.
    // A new source or Play request still waits for the foreground.
    let continues = replaced && !newSource && hasPart
    if phase == .background
      && ((changed && !continues) || (pressedPlay && player.rate == 0)
        || ((player.rate != 0 || goal != nil) && !Self.isAudible(player)))
    {
      phase = .suspended
    }
    // Reapplying the same paused value must not undo a Play from the system controls.
    if phase == .suspended || (paused && (changed || !wasPaused)) {
      let stops = paused && (playback != .idle || player.rate != 0)
      pause()
      if stops { stopped() }
    } else if phase == .foreground && (changed || pressedPlay) {
      play()
    } else if player.rate != 0 {
      if wasSilent && Self.isAudible(player) { activate?() }
      if previousRate != rate { player.rate = rate }
    }
    story.follow(phase == .suspended || ended ? nil : player)
  }

  private func install(_ item: AVPlayerItem) {
    let player = AVPlayer(playerItem: item)
    // A sentence must stop even while the main queue is busy.
    player.actionAtItemEnd = hasPart ? .pause : .none
    self.player = player
    measure(item)
    observe(AVPlayerItem.didPlayToEndTimeNotification, item) { $0.reachedEnd() }
    observe(AVPlayerItem.failedToPlayToEndTimeNotification, item) { $0.failed() }
    guard MediaPlayback.audioReports else { return }
    let current = load
    observers = [
      player.observe(\.timeControlStatus) { [weak self] observed, _ in
        let status = observed.timeControlStatus
        self?.later(current) { $0.statusChanged(status) }
      },
      item.observe(\.duration) { [weak self] _, _ in
        self?.later(current) { $0.reportDuration() }
      },
      item.observe(\.status, options: .initial) { [weak self] item, _ in
        switch item.status {
        case .failed: self?.later(current) { $0.failed() }
        case .readyToPlay: self?.later(current) { $0.loaded() }
        default: break
        }
      },
    ]
    guard MediaPlayback.audioTicks else { return }
    // It also runs when the time jumps and at a stop, which are reported on their own.
    ticker = player.addPeriodicTimeObserver(
      forInterval: CMTime(value: 1, timescale: 4), queue: .main
    ) { [weak self] _ in
      MainActor.assumeIsolated {
        guard let self, self.load == current, self.goal == nil, self.player?.rate != 0
        else { return }
        self.reportTime()
      }
    }
  }

  /// AudioLevel.swift replaces this in an app that reads how loud its audio plays.
  @inline(__always) private func measure<T>(_: T) {}

  private func reportDuration() {
    guard let item = player?.currentItem, item.status == .readyToPlay else { return }
    let seconds = item.duration.seconds
    guard seconds.isFinite, seconds > 0, seconds != length else { return }
    length = seconds
    send(.durationchange, seconds)
  }

  private func loaded() {
    reportDuration()
    guard let goal else { return }
    seek(to: goal)
    start()
  }

  /// Play what had to wait.
  func start() {
    if phase != .suspended && !paused { play() }
  }

  /// A ready item can still be at its end until the rewind lands.
  private var isWaitingToSeek: Bool {
    goal != nil && (hasPart || player?.currentItem?.status != .readyToPlay)
  }

  /// A tap that reaches a running player silences it for half a second.
  private var isWaitingToMeasure: Bool {
    MediaPlayback.audioLevel && player?.currentItem?.audioMix == nil
  }

  /// Go to a second, or to the end, without starting the player. A later call replaces this one.
  func seek(to seconds: Double) {
    guard seconds.isFinite, let player, let item = player.currentItem else { return }
    goal = max(0, seconds)
    seeks += 1
    guard item.status == .readyToPlay else { return }
    if ended { (ended, held) = (false, true) }
    var time = CMTime(seconds: max(0, seconds), preferredTimescale: 48_000)
    if hasPart {
      time = max(time, partStart)
      if item.forwardPlaybackEndTime.isNumeric { time = min(time, item.forwardPlaybackEndTime) }
    }
    if item.duration.isNumeric { time = min(time, item.duration) }
    let (current, seek) = (load, seeks)
    player.seek(to: time, toleranceBefore: .zero, toleranceAfter: .zero) { [weak self] _ in
      self?.later(current) { if $0.seeks == seek { $0.landed() } }
    }
  }

  private func landed() {
    goal = nil
    guard let player, let item = player.currentItem else { return }
    let atEnd = item.duration.isNumeric && player.currentTime() >= item.duration || atBoundary
    if ended {
      // The end overtook this seek and has reported the time.
      if atEnd { return }
      (ended, held) = (false, true)
    }
    // The end reports the time itself, unless the player goes on from the beginning.
    if atBoundary && started { return reachedEnd() }
    if atEnd && player.rate != 0 && !looping { return reachedEnd() }
    reportTime()
    guard atEnd else {
      if hasPart && !started { start() }
      if MediaPlayback.remoteSeek && phase != .suspended { story.follow(player) }
      return reportPlaying()
    }
    if player.rate != 0 { return reachedEnd() }
    ended = true
    story.follow(nil)
  }

  private func reportTime() {
    guard MediaPlayback.audioTicks, let seconds = player?.currentTime().seconds, seconds.isFinite
    else { return }
    send(.timeupdate, max(0, seconds))
  }

  /// Run on the main queue, unless another source is loaded by then.
  nonisolated private func later(
    _ load: Int, _ handle: @escaping @MainActor (AudioPlayer) -> Void
  ) {
    DispatchQueue.main.async { [weak self] in
      guard let self, self.load == load else { return }
      handle(self)
    }
  }

  private func observe(
    _ name: Notification.Name, _ item: AVPlayerItem, _ handle: @escaping (AudioPlayer) -> Void
  ) {
    let current = load
    center.append(
      NotificationCenter.default.addObserver(forName: name, object: item, queue: .main) {
        [weak self] _ in
        MainActor.assumeIsolated {
          guard let self, self.load == current else { return }
          handle(self)
        }
      })
  }

  private var atBoundary: Bool {
    guard hasPart, let item = player?.currentItem else { return false }
    let time = item.currentTime()
    return (item.forwardPlaybackEndTime.isNumeric && time >= item.forwardPlaybackEndTime)
      || (item.duration.isNumeric && time >= item.duration)
  }

  private func reachedEnd() {
    guard let player, !ended else { return }
    if hasPart {
      guard goal == nil && atBoundary else { return }
      if looping {
        pause()
        return seek(to: partStart.seconds)
      }
    } else if looping {
      return player.seek(to: .zero)
    }
    ended = true
    story.follow(nil)
    playback = .idle
    pause()
    reportTime()
    send(.ended)
  }

  private func statusChanged(_ status: AVPlayer.TimeControlStatus) {
    guard let player, phase != .suspended, !ended else { return }
    if status == .paused { return holdIfStopped() }
    guard player.rate != 0 else { return }
    began()
    guard MediaPlayback.audioBuffering else { return }
    if status == .waitingToPlayAtSpecifiedRate && playback != .waiting {
      playback = .waiting
      send(.waiting)
    } else if status == .playing && playback != .playing {
      playback = .playing
      reportPlaying()
    }
  }

  /// A move on its way reports on arrival from which second the sound goes on.
  private func reportPlaying() {
    guard MediaPlayback.audioBuffering, playback == .playing, goal == nil, let player,
      player.rate != 0, player.currentTime().isNumeric
    else { return }
    send(.playing, max(0, player.currentTime().seconds))
  }

  /// Headphones that come off, a call and another app all stop a player that should run.
  private var isStopped: Bool {
    started && player?.rate == 0 && player?.currentItem?.status != .failed && !atBoundary
  }

  private func holdIfStopped() {
    if isStopped { hold() }
  }

  private func hold() {
    (held, owesPause, started) = (true, true, false)
    stopped()
  }

  private func stopped() {
    playback = .idle
    reportTime()
    send(.pause)
  }

  /// Report after the scene update or the callback that is running now.
  private func send(_ event: SceneNativeEvent, _ seconds: Double = 0, address: String? = nil) {
    guard MediaPlayback.audioReports else { return }
    let seek = seeks
    later(load) { [source = address ?? source] in
      if MediaPlayback.audioPart && event == .ended && $0.seeks != seek { return }
      if event == .pause { $0.owesPause = false }
      $0.report?(event, seconds, source)
    }
  }

  /// Keep the address so a redraw cannot start another load.
  private func failed() {
    unload()
    send(.mediaerror)
  }

  /// Forget the source and what the system did to it.
  func stop() {
    unload()
    source = ""
    paused = true
    (held, owesPause) = (false, false)
  }

  private func unload() {
    story.follow(nil)
    center.forEach(NotificationCenter.default.removeObserver)
    center = []
    observers = []
    if let ticker { player?.removeTimeObserver(ticker) }
    ticker = nil
    player?.pause()
    player?.replaceCurrentItem(with: nil)
    player = nil
    load += 1
    length = 0
    if MediaPlayback.audioPart { partStart = .invalid }
    ended = false
    playback = .idle
    started = false
    goal = nil
  }

  deinit {
    if let ticker { player?.removeTimeObserver(ticker) }
    center.forEach(NotificationCenter.default.removeObserver)
    player?.pause()
    player?.replaceCurrentItem(with: nil)
  }

  static func url(
    _ source: String, bundle: URL = Bundle.main.bundleURL, mac: (String, String)? = nil
  ) -> URL? {
    if let url = URL(string: source), let scheme = url.scheme?.lowercased(), scheme != "app" {
      guard ["https", "http"].contains(scheme), url.host?.isEmpty == false else { return nil }
      return url
    }
    var path = source
    if path.hasPrefix("app:/") {
      path.removeFirst(5)
      let files = ExactAppFiles(home: NSHomeDirectory(), mac: mac)
      // A missing file must not play a bundled one with the same name.
      let folder = String(decoding: path.utf8.prefix { $0 != UInt8(ascii: "/") }, as: UTF8.self)
      if files.root(folder) != nil { return files.url(source) }
    }
    while path.hasPrefix("./") { path.removeFirst(2) }
    guard !path.contains(":") else { return nil }
    return ExactAppFiles.bundledMedia(path, in: bundle)
  }
}
