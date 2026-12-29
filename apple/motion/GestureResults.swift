import ObjectiveC
import UIKit

@MainActor private final class GestureResults {
  static let key = unsafeBitCast(GestureResults.self, to: UnsafeRawPointer.self)
  var pending: [UInt64: [UInt32: (Bool) -> Void]] = [:]

  static func of(_ owner: GestureSessionHost) -> GestureResults {
    if let current = objc_getAssociatedObject(owner, key) as? GestureResults { return current }
    let results = GestureResults()
    objc_setAssociatedObject(owner, key, results, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return results
  }
}

@MainActor func gestureStarted(
  _ owner: GestureSessionHost, _ node: UInt64, _ channel: UInt32, _ target: UInt32, _ skipped: Bool
) {
  guard let host = owner.sessionView, let raw = owner.raw else { return }
  let results = GestureResults.of(owner)
  results.pending[node]?.removeValue(forKey: channel)?(false)
  guard !skipped, exact_gesture_style_active(raw, node, channel) else { return }
  results.pending[node, default: [:]][channel] = MotionResults.of(host).group(target).start()
}

@MainActor func gestureEnded(_ owner: GestureSessionHost, _ retired: UInt64? = nil) {
  guard let raw = owner.raw else { return }
  let results = GestureResults.of(owner)
  for (node, tracks) in results.pending {
    for (channel, end) in tracks
    where retired == node || !exact_gesture_style_active(raw, node, channel) {
      results.pending[node]?[channel] = nil
      end(retired != node)
    }
    if results.pending[node]?.isEmpty == true { results.pending[node] = nil }
  }
}
