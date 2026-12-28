import AVKit
import UIKit

enum SceneNativeEvent {
  case play, playing, pause, ended, mediaerror, timeupdate, durationchange, ratechange, seeked
}
struct ExactSceneVideoMedia { let flags, fit: UInt32, volume, rate, position: Float }
enum SceneTable: UInt32 { case videomedia }

@MainActor var applicationState = UIApplication.State.active
@MainActor private var source = ""

/// A scene with one video.
struct Snapshot {
  let raw: UnsafeRawPointer? = nil
  let media: ExactSceneVideoMedia
  func row(_ id: UInt32, _ table: SceneTable) -> ExactSceneVideoMedia? { media }
  func name(_ id: UInt32) -> String { "" }
  func nativeTarget(_ id: UInt32) -> UInt32? { id }
}

func exact_snapshot_side_text(
  _ raw: UnsafeRawPointer?, _ table: UInt32, _ node: UInt64, _ count: UnsafeMutablePointer<Int>
) -> UnsafePointer<UInt8>? { nil }
@MainActor func stringBytes(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String
{ source }

final class SessionView: UIView {
  var snapshot: Snapshot?
  var views: [UInt32: UIView] = [:]
  var log: [String] = []

  func nativeInput(_ target: UInt32, _ event: SceneNativeEvent, request: UInt64, value: String) {
    precondition(value.utf8.elementsEqual(source.utf8), "\(event) names \(value)")
    let seconds = Double(bitPattern: request)
    log.append(seconds == 0 ? "\(event)" : "\(event) \((seconds * 100).rounded() / 100)")
  }
}

@main
struct VideoReportsProbe {
  @MainActor static let session = SessionView()

  @MainActor static func run(_ seconds: Double) {
    let end = Date(timeIntervalSinceNow: seconds)
    while Date() < end {
      // A seek ends when the layer shows its frame.
      CATransaction.flush()
      RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.02))
    }
  }

  @MainActor static func wait(_ what: String, _ ready: () -> Bool) {
    let deadline = Date(timeIntervalSinceNow: 15)
    while !ready() {
      guard Date() < deadline else { fatalError("\(what): \(session.log)") }
      run(0.02)
    }
  }

  @MainActor static func expect(_ events: [String], _ what: String) {
    wait(what) { session.log.count >= events.count }
    run(0.4)
    precondition(session.log == events, "\(what): \(session.log)")
    session.log = []
  }

  @MainActor static func main() throws {
    let assets = Bundle.main.bundleURL.appendingPathComponent("assets")
    try FileManager.default.createDirectory(at: assets, withIntermediateDirectories: true)
    try Data(CLIP_BYTES).write(to: assets.appendingPathComponent("clip.mp4"))
    try Data("no film".utf8).write(to: assets.appendingPathComponent("broken.mp4"))
    let view = SceneVideoView(frame: CGRect(x: 0, y: 0, width: 64, height: 48))
    let window = UIWindow(frame: view.bounds)
    window.rootViewController = UIViewController()
    window.rootViewController!.view.addSubview(view)
    window.isHidden = false
    session.views[1] = view
    func author(
      paused: Bool, loop: Bool = false, position: Float = -1, muted: Bool = true, rate: Float = 1,
      controls: Bool = false, _ name: String = "clip"
    ) {
      source = "assets/\(name).mp4"
      let flags: UInt32 =
        (paused ? 1 : 0) | (loop ? 2 : 0) | (muted ? 4 : 0) | 16 | (controls ? 32 : 0)
      session.snapshot = Snapshot(
        media: ExactSceneVideoMedia(
          flags: flags, fit: 0, volume: 1, rate: rate, position: position))
      session.syncVideoFace(1)
    }
    func player() -> AVPlayer {
      (view.layer.sublayers!.lazy.compactMap { $0 as? AVPlayerLayer }.first)!.player!
    }
    func ran(_ event: String) -> Bool {
      event.hasPrefix("timeupdate") || event.hasPrefix("playing")
    }
    // The person uses the system controls, which change the player itself.
    func scrub(_ seconds: Double) {
      let time = CMTime(seconds: seconds, preferredTimescale: 600)
      player().seek(to: time, toleranceBefore: .zero, toleranceAfter: .zero)
    }

    func decode() {
      let output = AVPlayerItemVideoOutput(pixelBufferAttributes: nil)
      output.suppressesPlayerRendering = true
      player().currentItem!.add(output)
    }
    author(paused: true, position: 0)
    precondition(view.resumeAt == nil)
    precondition(player().currentItem!.status == .unknown)
    decode()
    view.seek(to: 2)
    view.seek(to: 4)
    precondition(player().currentItem!.status == .unknown)
    expect(["durationchange 8.0", "timeupdate 4.0", "seeked"], "the last move while loading")

    view.seek(to: 3)
    author(paused: true, loop: true, position: 0)
    author(paused: true, position: 0)
    decode()
    expect(["timeupdate 3.0", "seeked"], "a pending move across loop changes")
    view.resetRecycledVideo()
    author(paused: true, position: 1)
    decode()
    expect(["durationchange 8.0", "timeupdate 1.0", "seeked"], "an initial currentTime")
    view.resetRecycledVideo()
    author(paused: true)
    expect(["durationchange 8.0"], "a loaded video")
    author(paused: false)
    wait("no times of a playing video") { session.log.count > 3 }
    precondition(
      session.log[0] == "play" && session.log[1].hasPrefix("playing"), "\(session.log)")
    let times = session.log.dropFirst(2).compactMap { Double($0.split(separator: " ")[1]) }
    precondition(times == times.sorted() && times.last! < 2, "\(session.log)")
    player().pause()
    wait("no pause from the controls") { session.log.contains("pause") }
    let before = session.log.prefix { $0 != "pause" }
    precondition(before.last!.hasPrefix("timeupdate"), "\(session.log)")
    run(0.4)
    session.log = []
    author(paused: true)
    expect([], "the app heard of its own state")

    // A command-line simulator probe has no scene to present a paused frame.
    // Give the decoder an output so AVFoundation can finish the seek.
    decode()
    view.seek(to: 4)
    for _ in 0..<2 {
      view.seek(to: 2)
      expect(["timeupdate 2.0", "seeked"], "a move of a paused video")
    }
    scrub(5)
    expect(["timeupdate 5.0"], "a move with the controls")
    author(paused: true, position: 7.7)
    expect(["timeupdate 7.7", "seeked"], "a new currentTime")
    player().play()
    wait("no end") { session.log.contains("ended") }
    run(0.4)
    precondition(session.log.first == "play" && !session.log.contains("pause"), "\(session.log)")
    precondition(session.log.suffix(2) == ["timeupdate 8.0", "ended"], "\(session.log)")
    session.log = []

    // The app hides. Its video goes on when it shows, so that is no stop.
    author(paused: false, position: 1)
    author(paused: true, position: 1)
    author(paused: false, position: 1)
    wait("no second start") { session.log.last?.hasPrefix("timeupdate") == true }
    precondition(session.log.contains { $0.hasPrefix("playing 1.") }, "\(session.log)")
    view.seek(to: 3)
    wait("a move of a playing video") { session.log.contains { $0.hasPrefix("playing 3.") } }
    run(0.4)
    precondition(session.log.filter { $0.hasPrefix("playing 3.") }.count == 1, "\(session.log)")
    applicationState = .background
    player().pause()
    run(0.4)
    precondition(session.log.last != "pause", "leaving the app counted as a stop")
    session.log = []
    NotificationCenter.default.post(
      name: UIApplication.willEnterForegroundNotification, object: nil)
    applicationState = .active
    NotificationCenter.default.post(name: UIApplication.didBecomeActiveNotification, object: nil)
    wait("the video did not go on") { session.log.count > 2 }
    precondition(session.log.allSatisfy(ran), "\(session.log)")
    // The controls own playback, and the video stays paused when the app shows.
    applicationState = .background
    player().pause()
    run(0.4)
    session.log = []
    applicationState = .active
    NotificationCenter.default.post(name: UIApplication.didBecomeActiveNotification, object: nil)
    expect(["pause"], "a stop that outlasted the hidden app")

    // A video that may play on in the background can only be stopped there.
    player().audiovisualBackgroundPlaybackPolicy = .continuesIfPossible
    player().play()
    wait("no start before the app hides") { session.log.contains("play") }
    applicationState = .background
    run(0.4)
    session.log = []
    player().pause()
    wait("no pause in the background") { session.log.contains("pause") }
    applicationState = .active

    // Changing `loop` during playback should deliver no pause, play or end event.
    author(paused: true, position: 1)
    run(0.4)
    session.log = []
    author(paused: false, position: 1)
    wait("the video did not start") { session.log.contains("play") }
    session.log = []
    author(paused: false, loop: true, position: 7.6)
    wait("no second pass") {
      session.log.contains("seeked")
        && session.log.contains { $0.hasPrefix("timeupdate 0") || $0.hasPrefix("timeupdate 1") }
    }
    precondition(session.log.filter { !ran($0) } == ["seeked"], "\(session.log)")
    author(paused: true)
    wait("no pause with a new loop") { session.log.contains("pause") }
    run(0.4)
    session.log = []

    view.seek(to: 5)
    for (name, loop) in [
      ("が", false), ("か\u{3099}", false), ("broken", false), ("clip", false), ("broken", true),
    ] {
      author(paused: true, loop: loop, name)
      expect([name == "clip" ? "durationchange 8.0" : "mediaerror"], "\(name) \(loop)")
    }
    // The node goes, and the view shows the same source for another one.
    author(paused: true)
    expect(["durationchange 8.0"], "a source after a broken one")
    view.resetRecycledVideo()
    author(paused: true)
    expect(["durationchange 8.0"], "a view for another node")

    // What a person chose in the system controls outlasts a change of `loop` alone.
    author(paused: false, controls: true)
    var transport: AVPlayerViewController {
      window.rootViewController!.children.first as! AVPlayerViewController
    }
    var shown: AVPlayer { transport.player! }
    func state() -> String {
      "rate \(shown.rate) of \(shown.defaultRate) at \(shown.currentTime().seconds)"
        + " muted \(shown.isMuted) volume \(shown.volume)"
    }
    func choose(_ rate: Float) {
      transport.selectSpeed(transport.speeds.first { $0.rate == rate }!)
    }
    func holds(_ what: String, _ kept: () -> Bool) {
      wait("\(what) in a new pass") { shown.currentItem?.status == .readyToPlay }
      run(0.4)
      precondition(kept(), "\(what): \(state())")
    }
    wait("no start with controls") { shown.rate == 1 }
    session.log = []
    choose(1.5)
    wait("no speed from the controls") { session.log.contains("ratechange 1.5") }
    precondition(shown.rate == 1.5, state())
    shown.pause()
    run(0.4)
    session.log = []
    // The speed of a stopped video is the one that Play starts at.
    choose(0.5)
    expect(["ratechange 0.5"], "a speed in a pause")
    choose(1.5)
    expect(["ratechange 1.5"], "another speed in a pause")
    precondition(shown.rate == 0, state())
    shown.isMuted = false
    shown.volume = 0.3
    shown.seek(
      to: CMTime(seconds: 4, preferredTimescale: 600), toleranceBefore: .zero, toleranceAfter: .zero
    )
    wait("no move with controls") { shown.currentTime().seconds == 4 }
    func chosen() -> Bool { !shown.isMuted && shown.volume == 0.3 && shown.defaultRate == 1.5 }
    for loop in [true, false, true, false] {
      let player = shown
      let item = shown.currentItem
      author(paused: false, loop: loop, controls: true)
      holds("a stopped video, loop \(loop)") {
        shown === player && shown.currentItem !== item && chosen() && shown.rate == 0
          && abs(shown.currentTime().seconds - 4) < 0.05
      }
    }
    shown.play()
    wait("no Play with controls") { shown.currentTime().seconds > 4.2 }
    for loop in [true, false] {
      author(paused: false, loop: loop, controls: true)
      holds("a video that plays, loop \(loop)") {
        chosen() && shown.rate == 1.5 && shown.currentTime().seconds > 4.2
      }
    }
    // Two changes before the first one's item arrives end at the last.
    author(paused: false, loop: true, controls: true)
    author(paused: false, controls: true)
    holds("loop on and off") { chosen() && shown.rate == 1.5 && shown.currentTime().seconds > 4.2 }
    // What the app changes along with `loop` wins.
    author(paused: true, loop: true, controls: true)
    holds("an authored pause") { chosen() && shown.rate == 0 }
    shown.isMuted = true
    // The app writes what it heard, and then another speed.
    session.log = []
    author(paused: true, loop: true, rate: 1.5, controls: true)
    run(0.4)
    precondition(!session.log.contains { $0.hasPrefix("ratechange") }, "\(session.log)")
    author(paused: true, position: 2, muted: false, rate: 0.5, controls: true)
    holds("authored sound, speed and time") {
      !shown.isMuted && shown.rate == 0 && shown.defaultRate == 0.5
        && shown.currentTime().seconds == 2
        && session.log.filter { $0.hasPrefix("ratechange") } == ["ratechange 0.5"]
    }
    author(paused: false, loop: true, position: 2, muted: false, rate: 0.5, controls: true)
    holds("an authored Play") { shown.rate == 0.5 && shown.currentTime().seconds > 2 }

    // A finished video stays at its end, and Play then starts the pass that `loop` asks for.
    author(paused: false, position: 7.7, muted: false, rate: 1, controls: true)
    wait("no end with controls") { session.log.last == "ended" }
    author(paused: false, loop: true, position: 7.7, muted: false, rate: 1, controls: true)
    holds("a finished video") { shown.rate == 0 && shown.currentTime().seconds > 7.9 }
    shown.play()
    wait("no pass after the end") { (0.1..<3).contains(shown.currentTime().seconds) }

    session.log = []
    author(paused: false, position: 7.6, controls: true)
    wait("no end before Repeat") { session.log.last == "ended" }
    author(paused: true, loop: true, controls: true)
    holds("Repeat at the end") { shown.rate == 0 && shown.currentTime().seconds > 7.9 }
    author(paused: false, loop: false, controls: true)
    wait("Play with Repeat off did not restart the video") {
      shown.rate == 1 && (0.1..<3).contains(shown.currentTime().seconds)
    }

    // Another source starts at the speed that the app has by then.
    session.log = []
    author(paused: true, rate: 1.1, controls: true, "broken")
    author(paused: true, rate: 1.1, controls: true)
    wait("no next video") { session.log.contains("durationchange 8.0") }
    precondition(shown.defaultRate == 1.1, state())
    choose(1.5)
    wait("no speed on the next video") { session.log.contains("ratechange 1.5") }
    precondition(
      session.log.filter { $0.hasPrefix("ratechange") } == ["ratechange 1.5"], "\(session.log)")
    print("video reports passed")
  }
}
