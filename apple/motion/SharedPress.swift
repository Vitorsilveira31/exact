import UIKit

@MainActor
enum SharedPress {
  static func follows(_ row: ExactScenePressFeedback) -> Bool {
    row.flags & MotionPressFlag.followsControls != 0
  }

  private static func ancestors(_ id: UInt32, _ snapshot: Snapshot) -> some Sequence<UInt32> {
    sequence(first: id) { UInt32(exactly: snapshot.parent($0)) }.dropFirst()
  }

  // A button without local paint still needs the same tracking targets as a styled button.
  static func trackingRow(_ id: UInt32, _ snapshot: Snapshot) -> ExactScenePressFeedback? {
    guard let node = snapshot.node(id), node.flags & SceneFlag.pressable != 0,
      ancestors(id, snapshot).contains(where: { parent in
        guard let row: ExactScenePressFeedback = snapshot.row(parent, .pressfeedback) else {
          return false
        }
        return follows(row)
      })
    else { return nil }
    return ExactScenePressFeedback(
      node: id, opacity: 1, scale: 1, bg_light: 0, bg_dark: 0, flags: 0)
  }

  // Derive the union from live controls. A cancelled or recycled control cannot leave a
  // count behind, and a second finger keeps the fill until the last control lets go.
  static func refresh(_ host: MotionHost, on session: SessionView, animated: Bool) {
    guard let snapshot = session.snapshot else { return }
    var held = Set<UInt32>()
    for (id, state) in host.pressStates
    where id == state.owner && state.isPressed && state.control != nil {
      for parent in ancestors(state.owner, snapshot) {
        if let row = host.pressStates[parent]?.row, follows(row) {
          held.insert(parent)
        }
      }
    }
    for (id, state) in host.pressStates where follows(state.row) {
      let pressed = held.contains(id)
      if state.isPressed != pressed {
        host.pressStates[id]?.isPressed = pressed
        host.applyPressVisual(id, row: state.row, pressed: pressed, animated: animated, on: session)
      }
    }
  }
}
