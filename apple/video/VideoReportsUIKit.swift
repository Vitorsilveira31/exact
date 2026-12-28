import AVFoundation
import UIKit

let videoReturns: Notification.Name? = UIApplication.didBecomeActiveNotification

/// Leaving the app pauses the player, unless it may play on. That is no stop for the app.
@MainActor func pausedByLeaving(_ player: AVPlayer?) -> Bool {
  UIApplication.shared.applicationState == .background
    && player?.audiovisualBackgroundPlaybackPolicy != .continuesIfPossible
}

extension SessionView {
  func reportVideo(_ view: SceneVideoView, _ id: UInt32) {
    VideoReports.attach(view) { [weak self, weak view] event, seconds, source in
      guard let self, let view, self.views[id] === view,
        let target = self.snapshot?.nativeTarget(id)
      else { return }
      self.nativeInput(target, event, request: seconds.bitPattern, value: source)
    }
  }
}
