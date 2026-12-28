import UIKit

@MainActor func followDragTimeline(_ session: SessionView?, _ node: UInt64, _ offset: CGPoint) {
  guard let session, let id = UInt32(exactly: node), let host = MotionHost.attached(to: session)
  else { return }
  withoutMotionActions { host.timelines.follow(id, offset, host, session) }
}
