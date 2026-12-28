import UIKit

// Shadows UIKit's, so the probe decides.
final class UIAccessibility {
  class var isReduceMotionEnabled: Bool { UserDefaults.standard.bool(forKey: "still") }
}

enum SceneFlag {
  static let scrolls: UInt32 = 1, scrollCompletion: UInt32 = 2, scrollChanges: UInt32 = 4
}
struct ExactSceneTarget {
  var revision: UInt64, node: UInt32, generation: UInt32
}
func exact_session_scroll_interactive(_ session: UnsafeMutableRawPointer, _ active: Bool) {}
func exact_session_scroll_quiet(
  _ session: UnsafeMutableRawPointer, _ id: UInt32, _ lo: inout Double, _ hi: inout Double
) -> Bool { false }
func exact_session_take_renewed(
  _ session: UnsafeMutableRawPointer, _ context: UnsafeMutableRawPointer,
  _ emit: (UnsafeMutableRawPointer?, UInt32) -> Void
) {}
@MainActor func exact_session_scrolled(
  _ session: UnsafeMutableRawPointer, _ identity: UInt64, _ publication: UInt32,
  _ target: inout ExactSceneTarget, _ offset: Double, _ maximum: Double, _ completed: Bool
) -> Bool {
  let host = Unmanaged<SessionView>.fromOpaque(session).takeUnretainedValue()
  if completed { host.ends.append(offset) }
  return true
}

final class Snapshot {
  struct Node {
    let generation: UInt32 = 1
    var flags: UInt32
    var frame: CGRect
    var x: CGFloat { frame.minX }
    var y: CGFloat { frame.minY }
  }
  let header = (session: UInt64(1), generation: UInt32(1), revision: UInt64(1))
  func place(_ id: UInt32) -> Int { Int(id) }
  var height: CGFloat = 0
  var gone = false
  func node(_ id: UInt32) -> Node? {
    if gone && id == 2 { return nil }
    return switch id {
    case 1:
      Node(
        flags: SceneFlag.scrolls | SceneFlag.scrollCompletion,
        frame: CGRect(x: 0, y: 300, width: 200, height: 300))
    case 2: Node(flags: 0, frame: CGRect(x: 0, y: height, width: 1, height: 0))
    case 4: Node(flags: 0, frame: CGRect(x: 0, y: 20_000, width: 1, height: 0))
    default: Node(flags: SceneFlag.scrolls, frame: CGRect(x: 0, y: 0, width: 200, height: 600))
    }
  }
  func inert(_ id: UInt32) -> Bool { false }
  var paged = false
  func parent(_ id: UInt32) -> Int { id == 2 || id == 4 ? 1 : id == 1 && paged ? 3 : -1 }
}

func reorderCredit(_ host: SessionView, _ id: UInt32) -> UIEdgeInsets { .zero }

@MainActor final class SessionView: UIView {
  var joinsLayout = false
  let snapshot: Snapshot? = Snapshot()
  var views: [UInt32: UIView] = [:]
  let reports = ScrollReports()
  var ends: [Double] = []
  var savedY: [CGFloat] = []
  func acceptScrollPosition(
    _ scroll: UIScrollView, id: UInt32, axes: UInt32, destination: CGPoint? = nil
  ) {
    precondition(views[id] === scroll && axes == 2)
    savedY.append((destination ?? scroll.contentOffset).y)
  }
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
  func take() {}
  func refuse(_ message: String) { fatalError(message) }
  func sessionError() -> String { "scroll report refused" }
}

final class Transcript: CompletionScroll {
  var animatedTarget: CGPoint?
  override func setContentOffset(_ offset: CGPoint, animated: Bool) {
    if animated { animatedTarget = offset }
    super.setContentOffset(offset, animated: animated)
  }
  var holding = false
  var panning = false
  var coasting = false
  override var isTracking: Bool { holding }
  override var isDragging: Bool { panning }
  override var isDecelerating: Bool { coasting }
}
