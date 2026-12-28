// The parts of a session that AudioLevel.swift reads.
enum ModuleCallError: Error { case declaredRefusal(reason: String) }
@MainActor protocol ExactPlaybackLevels: AnyObject {
  func playbackLevels(_ id: String) -> AsyncThrowingStream<Double, any Error>
}
final class SessionView: UIView {
  var session: UnsafeMutableRawPointer? = UnsafeMutableRawPointer(bitPattern: 1)
  var views: [UInt32: UIView] = [:]
}
@MainActor private var looks = 0
@MainActor private var names = [(1, "spare"), (2, "note"), (3, "none"), (1, "both"), (2, "both")]
@MainActor func exact_app_modules_elements(
  _: UnsafeMutableRawPointer, _ id: UnsafePointer<UInt8>?, _ count: Int,
  _ context: UnsafeMutableRawPointer,
  _ each: @convention(c) (UnsafeMutableRawPointer?, UInt32) -> Void
) {
  looks += 1
  let id = String(decoding: UnsafeBufferPointer(start: id, count: count), as: UTF8.self)
  for (node, name) in names where name == id { each(context, UInt32(node)) }
}

/// A file with one loudness for each quarter of a second. Only its last channel sounds.
private struct Steps {
  static let seconds = 0.25
  let file: URL
  let peaks: [Float]

  init(_ peaks: [Float], rate: Double, channels: AVAudioChannelCount) throws {
    (self.peaks, file) = (
      peaks, FileManager.default.temporaryDirectory.appendingPathComponent("\(UUID()).wav")
    )
    let format = AVAudioFormat(standardFormatWithSampleRate: rate, channels: channels)!
    let step = Int(rate * Self.seconds)
    let frames = AVAudioFrameCount(step * peaks.count)
    let buffer = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: frames)!
    buffer.frameLength = frames
    for channel in 0..<Int(channels) {
      for frame in 0..<Int(frames) {
        // A square wave reaches its peak in every period.
        let wave: Float = frame / 16 % 2 == 0 ? 1 : -1
        buffer.floatChannelData![channel][frame] =
          channel == Int(channels) - 1 ? wave * peaks[frame / step] : 0
      }
    }
    let output = AVAudioFormat(
      commonFormat: .pcmFormatInt16, sampleRate: rate, channels: channels, interleaved: true)!
    try AVAudioFile(forWriting: file, settings: output.settings).write(from: buffer)
  }

  /// Whether a level is the loudest step of the period before a time. The time may be 30 ms off.
  func has(_ level: Double, at time: Double, rate: Double, volume: Double) -> Bool {
    func loudest(_ end: Double) -> Double {
      let steps = [end - 0.06 * rate, end].map { Int(max(0, $0) / Self.seconds) }
      return (steps[0]...steps[1]).map { Double($0 < peaks.count ? peaks[$0] : 0) }.max()!
    }
    return [-0.03, 0, 0.03].contains { abs(loudest(time + $0) * volume - level) < 0.02 }
  }
}

@MainActor private func turn(_ seconds: Double) {
  RunLoop.main.run(until: Date(timeIntervalSinceNow: seconds))
}

@MainActor private func wait(_ what: String, _ ready: () -> Bool) {
  let deadline = Date(timeIntervalSinceNow: 10)
  while !ready() {
    precondition(Date() < deadline, what)
    turn(0.01)
  }
}

extension AudioPeaks {
  /// A slot that a later part of the file takes over forgets the earlier peak.
  fileprivate static func checkLaterPart() {
    let peaks = AudioPeaks()
    peaks.state.withLock { $0.floats = true }
    let list = AudioBufferList.allocate(maximumBuffers: 1)
    let samples = UnsafeMutableBufferPointer<Float>.allocate(capacity: 800)
    list[0] = AudioBuffer(samples, numberOfChannels: 1)
    for (start, peak) in [(0.0, Float(0.9)), (20.0, 0.1)] {
      samples.update(repeating: peak)
      let time = CMTimeRange(
        start: CMTime(seconds: start, preferredTimescale: 8000),
        duration: CMTime(value: 800, timescale: 8000))
      peaks.add(list, samples.count, time)
      precondition(abs(peaks.level(at: start + 0.09, rate: 1) - Double(peak)) < 0.001)
    }
    precondition(peaks.level(at: 0.09, rate: 1) == 0)
  }
}

extension AudioPlayer {
  /// Plays a file to its end and compares each level with the file.
  fileprivate func check(
    _ steps: Steps, source: String, flags: UInt32, rate: Float, volume: Float, from: Float = -1
  ) throws {
    configure(source: source, flags: flags | 1, volume: volume, rate: rate, position: from)
    guard try level() == nil else { fatalError("a paused sound has a level") }
    configure(source: source, flags: flags, volume: volume, rate: rate, position: from)
    let heard = steps.peaks.map { Double($0 * volume) }
    var seen = Set<Int>()
    var looks = 0
    wait("\(source) does not end") {
      guard let level = try! level() else { return looks > 0 }
      precondition(player!.currentItem!.audioMix != nil, "it started without its tap")
      let time = player!.currentTime().seconds
      if level > 0 { looks += 1 }
      precondition(
        level == 0 && looks == 0
          || steps.has(level, at: time, rate: Double(rate), volume: Double(volume)),
        "\(level) at \(time) of \(heard) at rate \(rate)")
      if let step = heard.firstIndex(where: { abs($0 - level) < 0.02 }) { seen.insert(step) }
      return false
    }
    precondition(looks > 10 && seen.count >= steps.peaks.count - 1, "\(looks) looks, \(seen)")
  }
}

@MainActor private final class Heard {
  var levels: [Double] = []
  var ended = false
  var failure: (any Error)?
  func read(_ stream: AsyncThrowingStream<Double, any Error>) async {
    do { for try await level in stream { levels.append(level) } } catch { failure = error }
    ended = true
  }
}

@main
struct AudioLevel {
  @MainActor static func main() throws {
    AudioPeaks.checkLaterPart()
    let bundle = FileManager.default.temporaryDirectory.appendingPathComponent("\(UUID())")
    let assets = bundle.appendingPathComponent("assets")
    try FileManager.default.createDirectory(at: assets, withIntermediateDirectories: true)
    defer { try? FileManager.default.removeItem(at: bundle) }
    func add(_ steps: Steps, _ name: String) throws -> String {
      try FileManager.default.copyItem(at: steps.file, to: assets.appendingPathComponent(name))
      return "app:/assets/\(name)"
    }
    let wide = try Steps([0.2, 0.8, 0, 0.5, 1, 0.3], rate: 44100, channels: 2)
    let narrow = try Steps([0.9, 0.4, 0.6, 0.1, 0.7], rate: 8000, channels: 1)
    let (first, second) = (try add(wide, "wide.wav"), try add(narrow, "narrow.wav"))
    let view = SessionView()
    let (spare, sound) = (SceneAudioView(), SceneAudioView())
    view.views = [1: spare, 2: sound]
    let audio = sound.audio
    audio.resume()
    audio.configure(source: first, flags: 1, volume: 1, rate: 1, bundle: bundle)
    try audio.check(wide, source: first, flags: 0, rate: 1, volume: 1)
    audio.configure(source: second, flags: 1, volume: 1, rate: 1, bundle: bundle)
    try audio.check(narrow, source: second, flags: 0, rate: 1, volume: 0.5)
    try audio.check(narrow, source: second, flags: 0, rate: 0.5, volume: 1)
    audio.configure(source: first, flags: 1, volume: 1, rate: 1, bundle: bundle)
    try audio.check(wide, source: first, flags: 0, rate: 2, volume: 1)
    audio.configure(source: first, flags: 5, volume: 1, rate: 1, bundle: bundle)
    audio.configure(source: first, flags: 4, volume: 1, rate: 1)
    wait("a muted sound does not play") { audio.player!.currentTime().seconds > 0.1 }
    guard try audio.level() == 0 else { fatalError("a muted sound has a level") }

    let heard = Heard()
    let reading = Task { await heard.read(view.playbackLevels("note")) }
    wait("no first level") { heard.levels == [0] }
    spare.audio.resume()
    spare.audio.configure(source: first, flags: 0, volume: 1, rate: 1, bundle: bundle)
    wait("the other sound does not play") { (try! spare.audio.level() ?? 0) > 0 }
    turn(0.2)
    precondition(heard.levels == [0], "it reads another sound")
    audio.configure(source: second, flags: 1, volume: 1, rate: 1, bundle: bundle)
    audio.configure(source: second, flags: 0, volume: 1, rate: 1)
    wait("no levels") { heard.levels.count > 3 }
    wait("a level after the end") { audio.player!.rate == 0 && heard.levels.last == 0 }
    precondition(zip(heard.levels, heard.levels.dropFirst()).allSatisfy(!=))
    for peak in narrow.peaks.dropLast() {
      precondition(heard.levels.contains { abs($0 - Double(peak)) < 0.02 }, "no \(peak)")
    }
    let count = heard.levels.count
    turn(0.1)
    let settled = looks
    turn(0.3)
    precondition(looks == settled, "it looks at a sound that has ended")
    reading.cancel()
    wait("the stream goes on") { heard.ended }
    audio.configure(source: second, flags: 1, volume: 1, rate: 1)
    audio.configure(source: second, flags: 0, volume: 1, rate: 1)
    wait("the sound does not play again") { (try! audio.level() ?? 0) > 0 }
    turn(0.2)
    precondition(heard.levels.count == count && heard.failure == nil)
    precondition(looks == settled, "it looks for a reader that has gone")

    spare.audio.configure(source: first, flags: 1, volume: 1, rate: 1, bundle: bundle)
    let long = try add(
      Steps([Float](repeating: 0.6, count: 80), rate: 8000, channels: 1), "long.wav")
    audio.configure(source: long, flags: 1, volume: 1, rate: 1, bundle: bundle)
    audio.configure(source: long, flags: 0, volume: 1, rate: 1)
    wait("the long sound does not play") { audio.player!.currentTime().seconds > 0.3 }
    audio.suspend(playingOn: true)
    let either = Heard()
    Task { await either.read(view.playbackLevels("both")) }
    wait("no first level in the background") { !either.levels.isEmpty }
    turn(0.3)
    precondition(audio.player!.rate != 0 && either.levels == [0], "a level in the background")
    audio.resume()
    NotificationCenter.default.post(name: UIScene.didActivateNotification, object: nil)
    wait("no level after the return") { either.levels.contains { $0 > 0 } }

    let renamed = Heard()
    Task { await renamed.read(view.playbackLevels("late")) }
    wait("no first level of a later id") { renamed.levels == [0] }
    turn(0.2)
    names.append((2, "late"))
    wait("a playing sound that gets the id has no level") { renamed.levels.contains { $0 > 0 } }

    audio.configure(source: first, flags: 1, volume: 1, rate: 1, bundle: bundle)
    audio.configure(source: first, flags: 0, volume: 1, rate: 1)
    wait("the sound does not reach its pause") { audio.player!.currentTime().seconds > 0.6 }
    audio.seek(to: 0.51)
    var silent = 0
    wait("the sound does not go on") {
      let level = try! audio.level() ?? 0
      let time = audio.player!.currentTime().seconds
      if time < 0.7 {
        precondition(level == 0, "\(level) at \(time) of the part before the jump")
        silent += 1
      }
      return level > 0
    }
    precondition(silent > 5, "\(silent) looks after the jump")

    try Data("no sound".utf8).write(to: assets.appendingPathComponent("bad.wav"))
    let missing = Heard()
    Task { await missing.read(view.playbackLevels("none")) }
    wait("an id without a sound has a level") { missing.levels == [0] }
    let failing = Heard()
    Task { await failing.read(view.playbackLevels("note")) }
    audio.configure(source: "app:/assets/bad.wav", flags: 0, volume: 1, rate: 1, bundle: bundle)
    wait("a file without a track has a level") { failing.failure != nil }

    try FileManager.default.copyItem(
      atPath: "clip.mp4", toPath: assets.appendingPathComponent("film.mp4").path)
    let film = Heard()
    Task { await film.read(view.playbackLevels("note")) }
    audio.configure(source: "app:/assets/film.mp4", flags: 2, volume: 1, rate: 1, bundle: bundle)
    wait("a film without a sound track has a level") { film.failure != nil }
    turn(0.1)
    let time = audio.player!.currentTime()
    wait("a sound without a track to tap stops") { audio.player!.currentTime() != time }
    print("audio level passed")
  }
}
