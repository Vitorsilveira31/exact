import AVKit
import AppKit

typealias PictureControls = AVPlayerView

extension VideoPicture: @preconcurrency AVPlayerViewPictureInPictureDelegate {
  func preparePlayback() {}

  func playerViewWillStartPicture(inPicture view: AVPlayerView) { willOpen(view) }

  func playerViewDidStartPicture(inPicture _: AVPlayerView) { opened() }

  func playerViewDidStopPicture(inPicture view: AVPlayerView) { closed(view) }

  func playerView(_ view: AVPlayerView, failedToStartPictureInPictureWithError _: Error) {
    failed(view)
  }

  func playerView(
    _: AVPlayerView,
    restoreUserInterfaceForPictureInPictureStopWithCompletionHandler done: @escaping (Bool) -> Void
  ) { restore(done) }
}

@MainActor func adoptPicture(_ view: SceneVideoView, _ controls: AVPlayerView) {
  guard let picture = VideoPicture.of(view), picture.adopt(controls) else { return }
  controls.pictureInPictureDelegate = picture
}

@MainActor func keepsMacPicture(_ view: SceneVideoView) -> Bool {
  VideoPicture.of(view)?.outlivesPage() == true
}

@MainActor func detachMacPicture(_ view: SceneVideoView) { VideoPicture.detach(view) }

@MainActor func floatMacVideo(_ host: SessionView, _ kind: UInt32, _ word: UInt32) {
  VideoPicture.apply(host, kind == 84 ? word : nil)
}

@MainActor func readyMacPicture(
  _ view: SceneVideoView, _ host: SessionView, _ id: UInt32, _ row: ExactSceneVideoMedia?
) {
  VideoPicture.attach(view, host, id, row?.flags ?? 1) { [weak host, weak view] event, name in
    DispatchQueue.main.async {
      guard let host, !host.retired, let session = host.session, let view,
        host.views[id] === view, let scene = host.snapshot, let node = scene.node(id)
      else { return }
      let target = ExactSceneTarget(
        revision: scene.header.revision, node: id, generation: node.generation)
      if postAppNativeEvent(session, target, event.rawValue, name, scene) { host.take() }
    }
  }
}

extension SceneVideoView {
  /// The controls leave the page while the app's own window shows the picture.
  func pictureMoved(_ host: SessionView?) {
    updateVideoLayout()
    host?.keyViewLoopDirty = true
  }

  func pictureOpened() {}

  func pictureClosed(retired: Bool) { if retired { stopPlayback() } }
}

extension SessionView {
  func showForPicture() {
    guard let window else { return }
    NSApp.activate()
    if window.isMiniaturized { window.deminiaturize(nil) }
    window.makeKeyAndOrderFront(nil)
  }

  func runPosted() { if let session, exact_session_run(session) { take() } }
}
