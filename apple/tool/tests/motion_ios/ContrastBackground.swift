import UIKit

/// A change of contrast changes the resting background of a box and keeps a held one.
@MainActor func checkContrastBackground(_ session: SessionView, _ snap: Snapshot, _ wire: String) {
  let id: UInt32 = 602
  let view = UIView(frame: CGRect(x: 0, y: 0, width: 100, height: 40))
  session.addSubview(view)
  session.views[id] = view
  snap.nodes[id] = ExactSceneNode(node: id, generation: 1, width: 100, height: 40)
  snap.paints[id] = ExactScenePaint(
    node: id, background_light: 0x0102_03ff, background_dark: 0x0102_03ff)
  snap.keyframeAnims[id] = ExactSceneKeyframeAnim(node: id, flags: 1)
  snap.keyframeWires[id] = Array(wire.utf8)
  session.syncMotionApply([id])
  usleep(55_000)  // The track ends after 30 ms on blue.
  for raised in [false, true, false] {
    let pair = contrastPair(session, raised: raised)
    session.syncMotionApply([id])
    check(view.layer.backgroundColor?.components == [0, 0, 1, 1], "contrast dropped a held colour")
    let motion = MotionHost.attached(to: session)!
    let rest = motion.restingBackgroundColor(for: id, view: view, on: session)
    let shown = motion.resolvePackedColor(pair.0, pair.1, for: view, on: session).cgColor
    check(rest == shown, "the resting colour missed the contrast")
  }
}
