import AVFoundation
@_spi(Playback) import ExactAppModules
import MediaToolbox
import UIKit
import os

import enum ExactModules.ModuleCallError

/// The peaks that a player took from its file, one for every 10 ms of the file's time. A tap writes
/// them on the player's own thread, a little before the sound is heard.
private final class AudioPeaks: Sendable {
  private struct Peak {
    var at = -1
    var value: Float = 0
  }
  private struct State {
    var floats = false
    /// Where the last look was, and the place that the player went to last.
    var (last, from) = (0, 0)
    // Twenty seconds, since a fast player reads far ahead.
    var peaks = [Peak](repeating: Peak(), count: 2000)
  }
  private static let perSecond = 100.0
  private let state = OSAllocatedUnfairLock(initialState: State())

  static func of(_ tap: MTAudioProcessingTap) -> AudioPeaks {
    Unmanaged<AudioPeaks>.fromOpaque(MTAudioProcessingTapGetStorage(tap)).takeUnretainedValue()
  }

  func tap() -> MTAudioProcessingTap? {
    var callbacks = MTAudioProcessingTapCallbacks(
      version: kMTAudioProcessingTapCallbacksVersion_0,
      clientInfo: Unmanaged.passRetained(self).toOpaque(),
      init: { _, peaks, storage in storage.pointee = peaks },
      finalize: { tap in
        Unmanaged<AudioPeaks>.fromOpaque(MTAudioProcessingTapGetStorage(tap)).release()
      },
      prepare: { tap, _, format in
        let floats =
          format.pointee.mFormatFlags & kAudioFormatFlagIsFloat != 0
          && format.pointee.mBitsPerChannel == 32
        AudioPeaks.of(tap).state.withLock { $0.floats = floats }
      },
      unprepare: nil,
      process: { tap, frames, _, samples, count, flags in
        var time = CMTimeRange()
        let status = MTAudioProcessingTapGetSourceAudio(tap, frames, samples, flags, &time, count)
        guard status == noErr, time.start.isNumeric, time.duration.isNumeric else { return }
        AudioPeaks.of(tap).add(
          UnsafeMutableAudioBufferListPointer(samples), Int(count.pointee), time)
      })
    var tap: MTAudioProcessingTap?
    let status = MTAudioProcessingTapCreate(
      kCFAllocatorDefault, &callbacks, kMTAudioProcessingTapCreationFlag_PreEffects, &tap)
    if status != noErr { Unmanaged.passUnretained(self).release() }
    return tap
  }

  private func add(
    _ buffers: UnsafeMutableAudioBufferListPointer, _ frames: Int, _ time: CMTimeRange
  ) {
    let start = time.start.seconds * Self.perSecond
    let step = time.duration.seconds * Self.perSecond / Double(max(1, frames))
    state.withLockUnchecked { state in
      guard state.floats else { return }
      for buffer in buffers {
        guard let samples = buffer.mData?.assumingMemoryBound(to: Float.self) else { continue }
        let channels = Int(buffer.mNumberChannels)
        for frame in 0..<frames {
          let at = Int(start + Double(frame) * step)
          guard at >= 0 else { continue }
          let slot = at % state.peaks.count
          var peak = state.peaks[slot].at == at ? state.peaks[slot] : Peak(at: at)
          for channel in 0..<channels {
            peak.value = max(peak.value, abs(samples[frame * channels + channel]))
          }
          state.peaks[slot] = peak
        }
      }
    }
  }

  /// The highest peak of the 60 ms before a time, or of more of the file at a higher rate. What
  /// lies before the place that the player went to was not heard.
  func level(at seconds: Double, rate: Float) -> Double {
    guard seconds.isFinite else { return 0 }
    let end = max(0, Int(seconds * Self.perSecond))
    let start = max(0, end - Int((6 * rate).rounded(.up)) + 1)
    return state.withLock { state in
      if end < state.last || end > state.last + Int(Self.perSecond) { state.from = end }
      state.last = end
      return (max(start, state.from)...end).reduce(0) { level, at in
        let peak = state.peaks[at % state.peaks.count]
        return peak.at == at ? max(level, Double(peak.value)) : level
      }
    }
  }
}

extension AudioPlayer {
  /// Taps the sound of an item, which waits for it. A live stream has no track to tap and gets an
  /// empty mix.
  func measure(_ item: AVPlayerItem) {
    Task { @MainActor [weak self] in
      let mix = AVMutableAudioMix()
      if let track = try? await item.asset.loadTracks(withMediaType: .audio).first,
        let tap = AudioPeaks().tap()
      {
        let input = AVMutableAudioMixInputParameters(track: track)
        input.audioTapProcessor = tap
        mix.inputParameters = [input]
      }
      item.audioMix = mix
      if let self, player?.currentItem === item { start() }
    }
  }

  fileprivate var isHeard: Bool { phase == .foreground && player.map { $0.rate != 0 } == true }

  /// How loud the player is now, or nil while it is stopped or the app is in the background.
  fileprivate func level() throws -> Double? {
    guard isHeard, let player else { return nil }
    guard let tap = player.currentItem?.audioMix?.inputParameters.first?.audioTapProcessor else {
      throw ModuleCallError.declaredRefusal(reason: "The sound has no track to measure.")
    }
    guard player.timeControlStatus == .playing, !player.isMuted else { return 0 }
    let peak = AudioPeaks.of(tap).level(at: player.currentTime().seconds, rate: player.rate)
    return min(1, peak) * Double(player.volume)
  }
}

extension SessionView: ExactPlaybackLevels {
  /// Looks every 60 ms while the app shows and one of its sounds plays, since that sound can get
  /// this id. Otherwise it waits for a player to start or for the app to return.
  func playbackLevels(_ id: String) -> AsyncThrowingStream<Double, any Error> {
    AsyncThrowingStream(bufferingPolicy: .bufferingNewest(1)) { levels in
      let reading = Task { @MainActor [weak self] in
        let (wakes, wake) = AsyncStream<Void>.makeStream(bufferingPolicy: .bufferingNewest(1))
        let center = NotificationCenter.default
        let observers = [
          AVPlayer.rateDidChangeNotification, UIScene.didActivateNotification,
        ].map { center.addObserver(forName: $0, object: nil, queue: nil) { _ in wake.yield() } }
        defer { observers.forEach(center.removeObserver) }
        var waiting = wakes.makeAsyncIterator()
        var last: Double?
        do {
          while !Task.isCancelled {
            let level = try self?.playbackLevel(id)
            if last != level ?? 0 { levels.yield(level ?? 0) }
            last = level ?? 0
            if level != nil {
              try await Task.sleep(for: .milliseconds(60))
            } else {
              await waiting.next()
            }
          }
          levels.finish()
        } catch {
          levels.finish(throwing: error)
        }
      }
      levels.onTermination = { _ in reading.cancel() }
    }
  }

  /// If several sounds have this id, the one that plays counts. Without one the level is 0, and
  /// nil while no sound plays.
  private func playbackLevel(_ id: String) throws -> Double? {
    guard let session else { return nil }
    var nodes: [UInt32] = []
    withUnsafeMutablePointer(to: &nodes) { nodes in
      Array(id.utf8).withUnsafeBufferPointer { id in
        exact_app_modules_elements(session, id.baseAddress, id.count, nodes) {
          $0?.assumingMemoryBound(to: [UInt32].self).pointee.append($1)
        }
      }
    }
    for node in nodes {
      if let level = try (views[node] as? SceneAudioView)?.audio.level() { return level }
    }
    return views.values.contains { ($0 as? SceneAudioView)?.audio.isHeard == true } ? 0 : nil
  }
}
