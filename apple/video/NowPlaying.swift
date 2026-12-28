import AVFoundation
import MediaPlayer

/// The latest audible start owns the system transport across windows. A paused
/// story keeps Play until another one starts or the view gives up the item.
@MainActor
final class StoryPlayback: NSObject {
  private static let claimed = Notification.Name("ExactStoryClaimed")
  private weak var player: AVPlayer?
  private var fields: [String] = []
  private let artwork = NowPlayingArtwork()
  private var seek: (move: (Double, Bool) -> Void, ranges: NSKeyValueObservation?)?
  private var registeredSeeks = false
  private var active = false
  private var playing = false
  private var observations: [NSKeyValueObservation] = []

  func source(_ raw: String, _ flags: UInt32) -> String {
    fields = flags & 128 == 0 ? [] : raw.components(separatedBy: "\0")
    return fields.first ?? raw
  }

  func allowSeeking(_ enabled: Bool, _ move: @escaping (Double, Bool) -> Void) {
    seek = enabled ? (move, nil) : nil
  }

  private func registerSeeks(_ enabled: Bool) {
    guard enabled != registeredSeeks else { return }
    registeredSeeks = enabled
    let center = MPRemoteCommandCenter.shared()
    for command in [
      center.skipBackwardCommand, center.skipForwardCommand, center.changePlaybackPositionCommand,
    ] {
      (command as? MPSkipIntervalCommand)?.preferredIntervals = enabled ? [15] : []
      if enabled {
        command.addTarget(self, action: #selector(receive))
      } else {
        command.removeTarget(self)
      }
    }
  }

  private func watch<T>(_ player: AVPlayer, _ key: KeyPath<AVPlayer, T>) -> NSKeyValueObservation {
    player.observe(key) { [weak self] observed, _ in
      DispatchQueue.main.async {
        guard let self, self.player === observed else { return }
        self.update()
      }
    }
  }

  func follow(_ next: AVPlayer?) {
    if next !== player {
      relinquish()
      observations = []
      player = next
      playing = false
      guard let next else { return }
      observations = [
        watch(next, \.rate), watch(next, \.currentItem), watch(next, \.currentItem?.duration),
        watch(next, \.timeControlStatus),
      ]
    }
    update()
  }

  private func update() {
    guard let player, let item = player.currentItem, !player.isMuted, player.volume > 0,
      item.status != .failed, player.status != .failed
    else {
      playing = false
      return relinquish()
    }
    let started = !playing && player.rate > 0
    playing = player.rate > 0
    if started && !active {
      let center = NotificationCenter.default
      center.post(name: Self.claimed, object: self)
      center.addObserver(self, selector: #selector(relinquish), name: Self.claimed, object: nil)
      center.addObserver(
        self, selector: #selector(itemChanged), name: AVPlayerItem.timeJumpedNotification,
        object: nil)
      // AudioPlayer releases the controls itself, after deciding whether to loop.
      if player is AVQueuePlayer {
        center.addObserver(
          self, selector: #selector(itemChanged), name: AVPlayerItem.didPlayToEndTimeNotification,
          object: nil
        )
      }
      let commands = MPRemoteCommandCenter.shared()
      for command in [commands.playCommand, commands.pauseCommand, commands.togglePlayPauseCommand]
      {
        command.addTarget(self, action: #selector(receive))
      }
      active = true
    }
    guard active else { return }
    let duration = item.duration.seconds
    if MediaPlayback.remoteSeek {
      let enabled = seek != nil && duration.isFinite
      if !enabled {
        seek?.ranges = nil
      } else if seek?.ranges == nil {
        seek?.ranges = watch(player, \.currentItem?.seekableTimeRanges)
      }
      registerSeeks(enabled && !item.seekableTimeRanges.isEmpty)
    }
    let name =
      Bundle.main.object(forInfoDictionaryKey: "CFBundleDisplayName")
      ?? Bundle.main.object(forInfoDictionaryKey: "CFBundleName") ?? ""
    var info: [String: Any] = [
      MPMediaItemPropertyTitle: name,
      MPNowPlayingInfoPropertyPlaybackRate: player.timeControlStatus == .playing ? player.rate : 0,
    ]
    if fields.count == 5 {
      if !fields[1].isEmpty { info[MPMediaItemPropertyTitle] = fields[1] }
      info[MPMediaItemPropertyArtist] = fields[2]
      info[MPMediaItemPropertyAlbumTitle] = fields[3]
    }
    let cover = fields.count == 5 ? fields[4] : ""
    info[MPMediaItemPropertyArtwork] = artwork.at(cover, retry: started) { [weak self] in
      self?.update()
    }
    let elapsed = player.currentTime().seconds
    if elapsed.isFinite { info[MPNowPlayingInfoPropertyElapsedPlaybackTime] = elapsed }
    if duration.isFinite { info[MPMediaItemPropertyPlaybackDuration] = duration }
    MPNowPlayingInfoCenter.default().nowPlayingInfo = info
  }

  @objc nonisolated private func itemChanged(_ note: Notification) {
    guard let item = note.object as? AVPlayerItem else { return }
    let ended = note.name == AVPlayerItem.didPlayToEndTimeNotification
    DispatchQueue.main.async { [weak self] in
      guard let self, active, let player, player.currentItem === item else { return }
      // A looping video advances to the next item.
      if !ended { return update() }
      guard player.actionAtItemEnd == .pause, player.rate == 0 else { return }
      playing = false
      relinquish()
    }
  }

  @objc private func receive(_ event: MPRemoteCommandEvent) -> MPRemoteCommandHandlerStatus {
    guard MediaPlayback.remoteSeek else { return performCommand(event.command) }
    let seconds =
      (event as? MPChangePlaybackPositionCommandEvent)?.positionTime
      ?? (event as? MPSkipIntervalCommandEvent)?.interval
    return performCommand(event.command, seconds: seconds)
  }

  func performCommand(_ command: MPRemoteCommand, seconds: Double? = nil)
    -> MPRemoteCommandHandlerStatus
  {
    guard active, let player, let item = player.currentItem,
      item.status != .failed, !player.isMuted, player.volume > 0
    else { return .noActionableNowPlayingItem }
    let commands = MPRemoteCommandCenter.shared()
    if MediaPlayback.remoteSeek {
      let back = command === commands.skipBackwardCommand
      let relative = back || command === commands.skipForwardCommand
      if relative || command === commands.changePlaybackPositionCommand {
        guard registeredSeeks, let seek, item.duration.seconds.isFinite,
          !item.seekableTimeRanges.isEmpty, let seconds, seconds.isFinite, seconds >= 0
        else { return .commandFailed }
        seek.move(back ? -seconds : seconds, relative)
        return .success
      }
    }
    if command === commands.pauseCommand
      || (command === commands.togglePlayPauseCommand && player.rate != 0)
    {
      player.pause()
    } else if player.rate == 0 {
      guard !(item.currentTime().seconds >= item.duration.seconds) else { return .noSuchContent }
      do {
        if player is AVQueuePlayer {
          let session = AVAudioSession.sharedInstance()
          try session.setCategory(.playback, mode: .default)
          try session.setActive(true)
        } else {
          try activateSoundSession(longForm: true)
        }
      } catch { return .commandFailed }
      player.play()
    }
    update()
    return .success
  }

  @objc private func relinquish() {
    guard active else { return }
    active = false
    if MediaPlayback.remoteSeek {
      seek?.ranges = nil
      registerSeeks(false)
    }
    NotificationCenter.default.removeObserver(self)
    let commands = MPRemoteCommandCenter.shared()
    commands.playCommand.removeTarget(self)
    commands.pauseCommand.removeTarget(self)
    commands.togglePlayPauseCommand.removeTarget(self)
    MPNowPlayingInfoCenter.default().nowPlayingInfo = nil
    // Only the player that the system shows keeps its picture in memory.
    _ = artwork.at("") {}
  }

  isolated deinit { relinquish() }
}
