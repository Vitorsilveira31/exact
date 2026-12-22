extension SceneVideoView {
  private func waitFor(_ message: String, _ ready: () -> Bool) {
    let deadline = Date(timeIntervalSinceNow: 10)
    while !ready() {
      guard Date() < deadline else { fatalError(message) }
      // AVFoundation can update layer readiness without waking the main loop.
      CATransaction.flush()
      RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.02))
    }
  }

  private func checkStopped() {
    var drained = false
    DispatchQueue.main.async { drained = true }
    waitFor("main queue did not drain") { drained }
    precondition(
      foregroundObserver == nil && currentItemObserver == nil && presentationSizeObserver == nil
        && statusObserver == nil, "outgoing video still observes changes")
  }

  fileprivate func checkPlayback(_ url: URL) {
    installPlayer(url, seekTo: nil)
    guard let player else { fatalError("missing player") }
    waitFor("the clip did not load") { player.currentItem?.status == .readyToPlay }
    func author(_ flags: UInt32, _ volume: Float, _ rate: Float, _ position: Float) {
      configure(
        source: source, flags: flags, fit: 0, label: "", volume: volume, rate: rate,
        position: position)
    }
    author(1 | 4, 0.5, 2, 4)
    precondition(player.volume == 0.5 && player.rate == 0, "a new speed started a paused video")
    waitFor("a paused video did not seek") { abs(player.currentTime().seconds - 4) < 0.05 }
    author(4, 0.5, 2, 4)
    precondition(player.rate == 2, "the video did not start at its speed")
    author(4, 0.5, 0.5, 1)
    precondition(player.rate == 0.5, "the speed did not change during playback")
    waitFor("a playing video did not seek") { player.currentTime().seconds < 3 }
    resetRecycledVideo()
    // The looper adds its first item after `configure` returns.
    for next: UInt32 in [2, 0] {
      for loop in [2, next] {
        configure(
          source: url.lastPathComponent, flags: 1 | 4 | 16 | loop, fit: 0, label: "", position: 4)
      }
      waitFor("a looping video lost its first position") {
        self.player?.currentTime().seconds ?? 0 > 3.9
      }
      resetRecycledVideo()
    }
  }

  fileprivate func checkRetirement(_ url: URL) -> AVQueuePlayer {
    installPlayer(url, seekTo: nil)
    precondition(player?.currentItem != nil && currentItemObserver != nil)
    stop(keepingDisplay: true)
    checkStopped()
    stop()
    precondition(player == nil && playerLayer.player == nil, "ordinary removal kept the player")

    isLooping = true
    isPaused = false
    isMuted = false
    installPlayer(url, seekTo: nil)
    guard let queue = player else { fatalError("missing player") }
    waitFor("the loop did not start") {
      queue.currentItem?.status == .readyToPlay && queue.rate > 0 && playerLayer.isReadyForDisplay
    }
    precondition(
      foregroundObserver != nil && presentationSizeObserver != nil && statusObserver != nil)
    let item = queue.currentItem
    stop(keepingDisplay: true)
    NotificationCenter.default.post(
      name: UIApplication.willEnterForegroundNotification, object: nil)
    checkStopped()
    precondition(queue.rate == 0 && !isAudiblyPlaying, "outgoing video resumed")
    precondition(
      playerLayer.player === queue && queue.currentItem === item && looper != nil
        && playerLayer.isReadyForDisplay, "dismissal lost the displayed frame")

    resetRecycledVideo()
    precondition(
      playerLayer.player == nil && queue.currentItem == nil && looper == nil,
      "recycling retained the previous video")

    installPlayer(url, seekTo: nil)
    stop(keepingDisplay: true)
    guard let player, player.currentItem != nil else { fatalError("missing outgoing item") }
    return player
  }

  /// A video the app keeps plays from its folders, and its name cannot leave them.
  fileprivate func checkKeptFile(_ clip: URL) {
    let folder = URL(fileURLWithPath: NSHomeDirectory()).appendingPathComponent("tmp")
    try! FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let kept = folder.appendingPathComponent("\(UUID().uuidString).mp4")
    defer { try? FileManager.default.removeItem(at: kept) }
    try! FileManager.default.copyItem(at: clip, to: kept)
    configure(source: "app:/tmp/\(kept.lastPathComponent)", flags: 6, fit: 0, label: "")
    guard let queue = player else { fatalError("no player for saved video") }
    waitFor("saved video did not play") {
      queue.currentItem?.status == .readyToPlay && queue.rate > 0 && playerLayer.isReadyForDisplay
    }
    for name in ["missing.mp4", "../tmp/\(kept.lastPathComponent)", ""] {
      configure(source: "app:/tmp/\(name)", flags: 5, fit: 0, label: "")
      precondition(player == nil, "\(source) opened a file")
    }
  }
}

@main
struct VideoRetirement {
  @MainActor static func main() throws {
    // The assets of this program are beside it.
    let assets = Bundle.main.bundleURL.appendingPathComponent("assets")
    try FileManager.default.createDirectory(at: assets, withIntermediateDirectories: true)
    let clip = assets.appendingPathComponent("clip.mp4")
    try Data(CLIP_BYTES).write(to: clip)
    weak var retired: SceneVideoView?
    let queue = autoreleasepool {
      let view = SceneVideoView(frame: CGRect(x: 0, y: 0, width: 64, height: 48))
      // AVPlayerLayer needs a display target before it can present a frame.
      let window = UIWindow(frame: view.bounds)
      let root = UIViewController()
      window.rootViewController = root
      root.view.addSubview(view)
      window.isHidden = false
      defer {
        view.removeFromSuperview()
        window.isHidden = true
      }
      view.checkKeptFile(clip)
      retired = view
      view.checkPlayback(clip)
      return view.checkRetirement(clip)
    }
    precondition(retired == nil && queue.currentItem == nil, "dismissal did not release the video")
    print("video retirement passed")
  }
}
