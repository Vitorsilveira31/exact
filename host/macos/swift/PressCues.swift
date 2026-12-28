import AppKit

extension HapticFeedback {
  /// Plays the cue of the innermost control or field below the pointer.
  static func press(_ host: SessionView, _ event: NSEvent) {
    guard let snapshot = host.snapshot else { return }
    var hit = host.contentHit(at: event.locationInWindow, in: event.window?.contentView)
    while let view = hit, view !== host, !(view is NSScroller) {
      hit = view.superview
      let id =
        (view as? SceneBoxView)?.nodeId ?? macFieldNodeId(view) ?? macFormControlNodeId(view)
      // Every window's session hears each press.
      guard let id, let own = host.views[id], view.isDescendant(of: own),
        let node = snapshot.node(id),
        node.flags & (SceneFlag.pressable | SceneFlag.editable) != 0
      else { continue }
      guard node.flags & SceneFlag.disabled == 0, !snapshot.inert(id),
        let row: ExactScenePressCue = snapshot.row(id, .presscue), row.cue > 0,
        let raw = UInt8(exactly: row.cue - 1), let cue = HapticCue(rawValue: raw)
      else { return }
      return forSession(host).play(cue, in: view)
    }
  }
}
