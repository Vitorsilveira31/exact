import AVFoundation
import UIKit

enum SceneNativeEvent {
  case play, playing, pause, ended, mediaerror, timeupdate, durationchange, ratechange, seeked
}
let videoReturns: Notification.Name? = nil
@MainActor func pausedByLeaving(_: AVPlayer?) -> Bool { false }

/// Plays `numbers.mp4`, whose frames hold their own number as eight black or white fields.
@MainActor final class VideoPartProbe {
  let view = SceneVideoView(frame: CGRect(x: 0, y: 0, width: 128, height: 32))
  var log: [String] = []
  /// The numbers in the order in which they showed, and when.
  var frames: [(number: Int, at: Double)] = []
  var jumps = 0
  var output: (item: AVPlayerItem, frames: AVPlayerItemVideoOutput)?

  var player: AVPlayer { view.player! }

  func look() {
    guard let item = view.player?.currentItem else { return }
    if output?.item !== item {
      let format = [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA]
      output = (item, AVPlayerItemVideoOutput(pixelBufferAttributes: format))
      item.add(output!.frames)
    }
    let now = CACurrentMediaTime()
    let time = output!.frames.itemTime(forHostTime: now)
    guard output!.frames.hasNewPixelBuffer(forItemTime: time),
      let picture = output!.frames.copyPixelBuffer(forItemTime: time, itemTimeForDisplay: nil)
    else { return }
    CVPixelBufferLockBaseAddress(picture, .readOnly)
    defer { CVPixelBufferUnlockBaseAddress(picture, .readOnly) }
    let bytes = CVPixelBufferGetBaseAddress(picture)!.assumingMemoryBound(to: UInt8.self)
    let field = CVPixelBufferGetWidth(picture) / 8
    let row = CVPixelBufferGetHeight(picture) / 2 * CVPixelBufferGetBytesPerRow(picture)
    let number =
      (0..<8).reduce(0) { $0 * 2 + (bytes[row + ($1 * field + field / 2) * 4] > 127 ? 1 : 0) } - 1
    if number >= 0, frames.last?.number != number { frames.append((number, now)) }
  }

  func run(_ seconds: Double) {
    let end = Date(timeIntervalSinceNow: seconds)
    while Date() < end {
      CATransaction.flush()
      RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.004))
      look()
    }
  }

  func wait(_ what: String, _ ready: () -> Bool) {
    let deadline = Date(timeIntervalSinceNow: 20)
    while !ready() {
      guard Date() < deadline else { fatalError("\(what): \(log) \(runs())") }
      run(0.004)
    }
  }

  /// The first and last frame of each stretch that showed. A busy machine leaves frames out.
  func runs() -> [[Int]] {
    frames.map(\.number).reduce(into: []) { runs, number in
      if let last = runs.last?[1], number >= last, number <= last + 15 {
        runs[runs.count - 1][1] = number
      } else {
        runs.append([number, number])
      }
    }
  }

  /// These stretches showed and no other frame, and these events came.
  func expect(_ parts: [[Int]], _ events: [String], _ what: String) {
    let runs = runs()
    precondition(runs.count == parts.count, "\(what): \(runs) \(log)")
    for (run, part) in zip(runs, parts) {
      precondition(
        (part[0]...part[0] + 15).contains(run[0]) && (part[1] - 15...part[1]).contains(run[1]),
        "\(what): \(runs) \(log)")
    }
    precondition(runs.last?[1] == parts.last?[1], "\(what) rests elsewhere: \(runs)")
    precondition(log == events, "\(what): \(log)")
    log = []
    frames = []
  }

  func author(
    _ start: Double?, _ end: Double?, paused: Bool = false, loop: Bool = false,
    position: Float = -1, _ name: String = "numbers"
  ) {
    let times = [start, end].map { $0.map { String($0.bitPattern, radix: 16) } ?? "" }
    let whole = start == nil && end == nil
    view.configure(
      source: (["assets/\(name).mp4"] + (whole ? [] : times)).joined(separator: "\0"),
      flags: (paused ? 1 : 0) | (loop ? 2 : 0) | 4 | 16 | (whole ? 0 : 1024), fit: 0, label: "",
      position: position)
  }

  /// Shows a part at rest and then plays it.
  func play(_ start: Double, _ end: Double, loop: Bool = false) {
    author(start, end, paused: true, loop: loop)
    run(0.3)
    (frames, log) = ([], [])
    author(start, end, loop: loop)
  }

  func ended(_ count: Int = 1) {
    wait("no end \(count)") { log.filter { $0 == "ended" }.count >= count }
    run(0.4)
  }

  /// Plays until this frame has shown.
  func past(_ number: Int) {
    wait("no frame \(number)") { frames.contains { $0.number >= number } }
  }

  func check() throws {
    let assets = Bundle.main.bundleURL.appendingPathComponent("assets")
    try FileManager.default.createDirectory(at: assets, withIntermediateDirectories: true)
    try Data(NUMBERS_BYTES).write(to: assets.appendingPathComponent("numbers.mp4"))
    try Data(FAST_BYTES).write(to: assets.appendingPathComponent("fast.mp4"))
    let window = UIWindow(frame: view.bounds)
    window.rootViewController = UIViewController()
    window.rootViewController!.view.addSubview(view)
    window.isHidden = false
    var updates: [Double] = []
    var ends: [Double] = []
    VideoReports.attach(view) { [self] event, seconds, _ in
      if event == .timeupdate {
        updates.append(seconds)
        return
      }
      if event == .ended { ends.append(updates.last ?? -1) }
      if event != .durationchange && event != .playing { log.append("\(event)") }
    }

    // The system pauses a muted player in the background. On return it must keep repeating
    // the same frames without reporting an end.
    author(1, 2, loop: true)
    past(37)
    let early = partTime(view, 0)
    precondition(partTime(view, 2.01) == 2, "the clock ran past the part")
    player.pause()
    NotificationCenter.default.post(
      name: UIApplication.willEnterForegroundNotification, object: nil)
    wait("no repeat after returning") { runs().count >= 2 }
    precondition(frames.allSatisfy { (30...59).contains($0.number) } && !log.contains("ended"))
    precondition(!updates.isEmpty && updates.allSatisfy { (1...2).contains($0) }, "\(updates)")
    // The system can pause the player without changing the authored pause setting.
    wait("playback after the repeat") {
      view.resumeAt == nil && player.timeControlStatus == .playing && log.last == "play"
    }
    player.pause()
    wait("the system pause") { log.last == "pause" }
    author(2, 3)
    precondition(view.resumeAt == nil && partTime(view, 0) == 1, "lost the queued part")
    player.play()
    ended(2)
    precondition(frames.last?.number == 89, "the queued part never played")
    author(1, 2, paused: true, position: 1.5)
    wait("currentTime in a paused part") { frames.last?.number == 45 && player.rate == 0 }
    // A seek can deliver the previous picture again while the new one loads.
    frames = Array(frames.suffix(1))
    log = []
    author(3, 5, paused: true)
    wait("a part before it plays") { frames.last?.number == 90 && view.resumeAt == nil }
    author(0, 1, paused: true)
    wait("another paused part") { frames.last?.number == 0 && view.resumeAt == nil }
    expect([[45, 45], [90, 90], [0, 0]], [], "changes to a paused video")
    author(0, 1)
    ended()
    expect([[0, 29]], ["play", "ended"], "one part")
    NotificationCenter.default.post(
      name: UIApplication.willEnterForegroundNotification, object: nil)
    precondition(player.rate == 0 && player.currentTime().seconds < 1, "a finished part resumed")
    author(0, 1, paused: true)
    author(0, 1)
    ended()
    expect([[0, 29]], ["play", "ended"], "the same part again")

    // Play must replace a pending seek to the end with a rewind.
    author(0, 1, paused: true, position: 1)
    author(0, 1, position: 1)
    precondition(view.resumeAt == .zero, "Play kept the seek to the end")
    ended()
    author(0, 1, loop: true)
    precondition(view.resumeAt == .zero, "no rewind on Repeat")
    wait("Repeat after the end") { player.timeControlStatus == .playing }

    // The next part starts where this one ends, and the picture goes on.
    play(0, 1)
    past(5)
    author(1, 2)
    // The arrival at an end counts as a jump too.
    let watch = NotificationCenter.default.addObserver(
      forName: AVPlayerItem.timeJumpedNotification, object: player.currentItem, queue: .main
    ) { [self] _ in
      MainActor.assumeIsolated { if player.currentTime().seconds < 1.9 { jumps += 1 } }
    }
    ended(2)
    NotificationCenter.default.removeObserver(watch)
    precondition(jumps == 0, "the player moved where two parts touch")
    let seam = frames.firstIndex { $0.number >= 30 }!
    let gap = frames[seam].at - frames[seam - 1].at
    expect([[0, 59]], ["play", "ended", "ended"], "two parts that touch")
    print("seam \(Int(gap * 1000)) ms")

    // The next part is elsewhere in the file, ahead or before.
    for (next, shown) in [((3.0, 4.0), [90, 119]), ((0.0, 0.5), [0, 14])] {
      play(1, 2)
      past(40)
      ends = []
      author(next.0, next.1)
      ended(2)
      precondition(ends == [2, next.1], "end times \(ends)")
      expect([[30, 59], shown], ["play", "ended", "ended"], "a part from elsewhere")
    }

    // A repeated part has no end until another one follows.
    play(1, 2, loop: true)
    wait("no third pass") { runs().count > 2 }
    author(3, 4, loop: true)
    past(92)
    author(0, 1)
    ended(3)
    precondition(runs().count > 4, "\(runs())")
    expect(
      Array(repeating: [30, 59], count: runs().count - 2) + [[90, 119], [0, 29]],
      ["play", "ended", "ended", "ended"], "a repeated part")

    // The app changes its mind before the part ends.
    play(0, 1)
    past(5)
    author(1, 2)
    author(0, 1)
    ended()
    expect([[0, 29]], ["play", "ended"], "a next part that was taken back")
    play(0, 1)
    past(5)
    author(1, 2)
    author(3, 4)
    past(20)
    // Delay the end notification. The decoder must hold the last frame until the seek.
    let limit = Date(timeIntervalSinceNow: 2)
    while player.rate != 0, player.currentTime().seconds < 1.05, Date() < limit {
      usleep(2_000)
    }
    precondition(player.currentTime().seconds <= 1, "the player ran past the part")
    ended(2)
    expect([[0, 29], [90, 119]], ["play", "ended", "ended"], "a next part that was replaced")

    // A time in the next part starts it at once.
    play(0, 1)
    past(5)
    author(3, 4)
    view.seek(to: 3.5)
    ended()
    precondition(runs().first![1] < 29, "the first part went on: \(runs())")
    frames = Array(frames.drop { $0.number < 90 })
    expect([[105, 119]], ["play", "ended"], "a part at once")

    // A move to the end ends the part, as one to the end of a file does.
    play(0, 1)
    past(5)
    view.seek(to: 1)
    ended()
    precondition(frames.last?.number == 29 && player.rate == 0, "\(runs())")
    precondition(log == ["play", "ended"], "\(log)")
    play(0, 1)
    past(5)
    author(8, 9)
    ended(2)
    precondition(frames.last?.number == 119 && player.rate == 0, "\(runs())")

    // An update of the view comes between the end of a part and the word of it.
    play(0, 1)
    past(5)
    author(1, 2)
    past(20)
    // Hold the main queue so the update precedes delivery of the boundary observer.
    let deadline = Date(timeIntervalSinceNow: 10)
    while player.rate != 0, player.currentTime().seconds < 1.05, Date() < deadline {
      usleep(2_000)
    }
    author(3, 4)
    ended(3)
    expect([[0, 59], [90, 119]], ["play", "ended", "ended", "ended"], "an update at the seam")

    // The system's own controls know the file alone.
    author(1, 2, paused: true)
    run(0.3)
    frames = []
    player.seek(to: CMTime(seconds: 3.2, preferredTimescale: 600))
    wait("the player stayed outside its part") { frames.last?.number == 30 }
    author(1, 2)
    past(35)
    player.seek(to: CMTime(seconds: 0.2, preferredTimescale: 600))
    ended()
    precondition(frames.last?.number == 59, "\(runs())")
    (frames, log) = ([], [])
    player.play()
    ended()
    precondition(frames.last?.number == 59 && runs().last![0] < 45, "\(runs())")
    (frames, log) = ([], [])

    // Frames that start at thirds of a tenth of a second.
    author(47.0 / 30, 81.0 / 30, paused: true)
    run(0.3)
    precondition(frames.map(\.number) == [47], "\(frames)")
    author(47.0 / 30, 81.0 / 30)
    ended()
    expect([[47, 80]], ["play", "ended"], "a part between two whole seconds")

    // Without its times the video goes on with the whole file.
    author(3, 3.5)
    ended()
    author(nil, nil)
    ended(2)
    expect(
      [[90, 104], [0, 119]], ["play", "ended", "play", "ended"], "the whole file after a part")

    // A part without an end goes to the end of the file, and one without a start begins with it.
    author(3, nil)
    ended()
    expect([[90, 119]], ["play", "ended"], "a part without an end")
    author(nil, 0.5)
    ended()
    expect([[0, 14]], ["play", "ended"], "a part without a start")

    // Another file starts its own part, and the part that waited goes with the old file.
    play(0, 1)
    past(5)
    author(3, 4)
    author(0, 0.5, "fast")
    ended()
    precondition(player.currentTime().seconds < 0.5, "\(runs())")
    (frames, log) = ([], [])
    author(nil, nil, paused: true)
    author(nil, nil)
    ended()
    expect([[0, 119]], ["play", "ended"], "the whole file again")
    view.resetRecycledVideo()
    precondition(
      !playsPart(view) && early == 1, "recycled part \(playsPart(view)), early time \(early)")
    frames = []
    author(nil, nil, loop: true, position: 3)
    past(95)
    let whole = player.currentItem
    author(1, 2, loop: true)
    precondition(player.currentItem === whole, "replaced the whole file")
    wait("the queued part") { frames.last.map { (30...59).contains($0.number) } == true }
    view.resetRecycledVideo()
    print("video part passed")
  }
}

@main
struct VideoPartProgram {
  @MainActor static func main() throws { try VideoPartProbe().check() }
}
