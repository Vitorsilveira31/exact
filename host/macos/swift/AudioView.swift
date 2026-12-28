import AVFoundation
import AppKit

/// A chapter belongs to its window even when the window is hidden or minimized.
final class SceneAudioView: NSView {
  let audio = AudioPlayer()

  override func viewDidMoveToWindow() {
    super.viewDidMoveToWindow()
    let center = NotificationCenter.default
    center.removeObserver(self)
    guard let window else { return audio.suspend(playingOn: false) }
    center.addObserver(
      self, selector: #selector(stop), name: NSWindow.willCloseNotification, object: window)
    audio.resume()
  }

  @objc func stop() { audio.stop() }

  override func hitTest(_ point: NSPoint) -> NSView? { nil }

  static func matching(_ kind: UInt32, _ id: UInt32, _ scene: Snapshot, _ existing: NSView?)
    -> NSView?
  {
    guard kind == SceneKind.video.rawValue,
      let _: ExactSceneAudioPlayback = scene.row(id, .audioplayback)
    else { return nil }
    return existing as? SceneAudioView ?? SceneAudioView(frame: .zero)
  }

  func configure(_ host: SessionView, _ id: UInt32, _ scene: Snapshot) {
    guard let row: ExactSceneAudioPlayback = scene.row(id, .audioplayback),
      let media: ExactSceneVideoMedia = scene.row(id, .videomedia)
    else { return stop() }
    if MediaPlayback.audioReports {
      audio.report = { [weak host, weak self] event, seconds, source in
        guard let host, let self, host.views[id] === self else { return }
        postMacMedia(host, id, event, request: seconds.bitPattern, source)
      }
    }
    let source = stringBytes {
      exact_snapshot_side_text(scene.raw, SceneTable.videomedia.rawValue, UInt64(id), $0)
    }
    audio.configure(
      source: source, flags: media.flags, volume: row.volume, rate: row.rate,
      position: media.position,
      bundle: Bundle.main.resourceURL ?? Bundle.main.bundleURL,
      mac: (Bundle.main.bundleIdentifier ?? "", NSTemporaryDirectory()))
  }
}
