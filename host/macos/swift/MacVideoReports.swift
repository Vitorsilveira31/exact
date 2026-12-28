import AVFoundation
import AppKit

/// A Mac app plays on behind other apps.
let videoReturns: Notification.Name? = nil
@MainActor func pausedByLeaving(_: AVPlayer?) -> Bool { false }

@MainActor func reportMacVideo(_ view: SceneVideoView, _ host: SessionView, _ id: UInt32) {
  VideoReports.attach(view) { [weak host, weak view] event, seconds, source in
    guard let host, let view, host.views[id] === view else { return }
    postMacMedia(host, id, event, request: seconds.bitPattern, source)
  }
}
