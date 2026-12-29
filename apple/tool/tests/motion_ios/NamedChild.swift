import UIKit

/// A dot in a card in a control shows the control's press.
@MainActor
func checkNamedChild(_ session: SessionView, _ snap: Snapshot) {
  let (control, card, dot): (UInt32, UInt32, UInt32) = (610, 611, 612)
  func mount(_ view: UIView, _ id: UInt32, in parent: UIView, _ parentId: Int64) {
    view.frame = CGRect(x: 0, y: 0, width: 40, height: 40)
    view.tag = Int(id)
    parent.addSubview(view)
    session.views[id] = view
    snap.nodes[id] = ExactSceneNode(node: id, generation: 1, width: 40, height: 40)
    snap.parents[id] = parentId
  }
  func press(_ id: UInt32, scale: Float, up: UInt32, _ also: UInt32 = 0) {
    snap.pressFeedback[id] = ExactScenePressFeedback(
      node: id, opacity: 0.5, scale: scale, bg_light: 0xff00_00ff, bg_dark: 0xff00_00ff,
      flags: MotionPressFlag.hasScale | also | up << MotionPressFlag.upShift)
  }
  let (first, box, inner) = (LinkFeedbackControl(), UIView(), UIView())
  first.dimsLink = true
  mount(first, control, in: session, 1)
  mount(box, card, in: first, Int64(control))
  mount(inner, dot, in: box, Int64(card))
  snap.effects[dot] = ExactSceneEffect(node: dot, opacity: 0.8)
  snap.transforms[dot] = ExactSceneTransform(
    node: dot, tx: 3, ty: 0, tx_pct: 0, ty_pct: 0, tz: 0, scale: 0, scale_y: 0)
  let all =
    MotionPressFlag.hasOpacity | MotionPressFlag.opacityAbsolute | MotionPressFlag.hasBg
  press(dot, scale: 1, up: 2, all)
  session.syncMotionApply([dot])
  func shows(_ scale: CGFloat, _ alpha: CGFloat, _ when: String) {
    let t = inner.layer.transform
    check(
      abs(t.m11 - scale) < 0.001 && abs(t.m22 - scale) < 0.001 && abs(t.m41 - 3) < 0.001
        && abs(inner.alpha - alpha) < 0.001,
      "\(when): the dot shows \(t.m11) at \(t.m41), alpha \(inner.alpha)")
  }

  first.isHighlighted = true
  triggerEvent(first, .touchDown)
  check(first.layer.animation(forKey: "exact.link") == nil, "the link dimmed with its dot")
  shows(1, 0.5, "a held control")
  let red = inner.layer.backgroundColor?.components ?? []
  check(red == [1, 0, 0, 1], "a held control: the dot's fill is \(red)")
  check(CATransform3DIsIdentity(first.layer.transform), "the control took the dot's scale")
  let grow = inner.layer.animation(forKey: "exact.press.transform")
  check(grow?.duration == 0.12, "the dot jumped to its pressed scale")
  first.isHighlighted = false
  triggerEvent(first, .touchDragExit)
  check(first.layer.animation(forKey: "exact.link") == nil && first.alpha == 1, "link release")
  shows(0, 0.8, "a finger that slid off")

  press(control, scale: 0.9, up: 0)
  session.syncMotionApply([control])
  triggerEvent(first, .touchDown)
  shows(1, 0.5, "a control with its own style")
  check(abs(first.layer.transform.m11 - 0.9) < 0.001, "the control kept still beside its dot")
  triggerEvent(first, .touchUpInside)
  snap.pressFeedback[control] = nil
  session.syncMotionApply([control])
  triggerEvent(first, .touchDown)
  shows(1, 0.5, "a control that lost its own style")

  // The dot is not in the revision that gives the control another view.
  let second = LinkFeedbackControl()
  second.dimsLink = true
  mount(second, control, in: session, 1)
  second.addSubview(box)
  session.syncMotionApply([control])
  check(first.allTargets.isEmpty, "a replaced control kept its press targets")
  shows(0, 0.8, "a replaced control")
  triggerEvent(second, .touchDown)
  shows(1, 0.5, "the next view of the control")
  second.isEnabled = false
  session.syncMotionApply([control])
  shows(0, 0.8, "a control that is disabled while it is held")
  second.isEnabled = true

  press(card, scale: 0.9, up: 1)
  session.syncMotionApply([card])
  snap.pressFeedback[dot] = nil
  session.syncMotionApply([dot])
  second.isHighlighted = true
  check(
    second.layer.animation(forKey: "exact.link") == nil,
    "the link dimmed while it still styled the card")
  second.isHighlighted = false
  snap.pressFeedback[card] = nil
  session.syncMotionApply([card])
  check(second.allTargets.isEmpty, "a control that names no child kept its press targets")
  second.isHighlighted = true
  check(second.layer.animation(forKey: "exact.link") != nil, "an unstyled link did not dim")
  second.isHighlighted = false
  // The same view moves from styling itself to styling the card.
  session.views[control] = nil
  session.views[card] = second
  press(card, scale: 0.9, up: 0)
  session.syncMotionApply([card])
  session.views[card] = box
  session.views[control] = second
  press(card, scale: 0.9, up: 1)
  session.syncMotionApply([card])
  second.isHighlighted = true
  check(second.layer.animation(forKey: "exact.link") == nil, "the link missed its new child")
  second.isHighlighted = false

  MotionHost.attached(to: session)?.resetRecycled(control, second, on: session)
  second.dimsLink = true
  second.isHighlighted = true
  check(
    second.layer.animation(forKey: "exact.link") != nil,
    "a plain link recycled before its child did not dim")
  second.isHighlighted = false
  snap.pressFeedback[card] = nil
  for id in [dot, card, control] {
    session.retireMotion(id)
    session.views.removeValue(forKey: id)?.removeFromSuperview()
    snap.nodes[id] = nil
  }
}

@MainActor
func checkSharedBackground(_ session: SessionView, _ snap: Snapshot) {
  let (row, pie, entry): (UInt32, UInt32, UInt32) = (620, 621, 622)
  let box = UIView()
  let first = UIControl()
  let second = UIControl()
  for (id, view) in [(row, box), (pie, first), (entry, second)] {
    view.tag = Int(id)
    (id == row ? session : box).addSubview(view)
    session.views[id] = view
    snap.nodes[id] = ExactSceneNode(node: id, generation: 1, width: 60, height: 60)
    snap.parents[id] = id == row ? 1 : Int64(row)
    if id != row { snap.nodes[id]?.flags = SceneFlag.pressable }
  }
  snap.pressFeedback[row] = ExactScenePressFeedback(
    node: row, opacity: 1, scale: 1, bg_light: 0xff00_00ff, bg_dark: 0xff00_00ff,
    flags: MotionPressFlag.hasBg | MotionPressFlag.followsControls)
  snap.pressFeedback[pie] = ExactScenePressFeedback(
    node: pie, opacity: 0.5, scale: 1, bg_light: 0, bg_dark: 0, flags: MotionPressFlag.hasOpacity)
  session.syncMotionApply([pie, entry, row])
  func red(_ expected: Bool, _ when: String) {
    let fill = box.layer.backgroundColor?.components
    check(
      (fill == [1, 0, 0, 1]) == expected, "shared fill \(when) was \(String(describing: fill))")
  }
  red(false, "before a press")
  triggerEvent(first, .touchDown)
  red(true, "with its own feedback")
  check(first.alpha == 0.5, "the shared fill replaced the button's own feedback")
  triggerEvent(second, .touchDown)
  triggerEvent(first, .touchDragExit)
  red(true, "while the other button is held")
  triggerEvent(second, .touchCancel)
  red(false, "after cancellation")
  triggerEvent(first, .touchDragEnter)
  session.syncMotionApply([row])
  red(true, "after re-entry and repaint")
  first.isEnabled = false
  session.syncMotionApply([pie])
  red(false, "after disabling")
  triggerEvent(second, .touchDown)
  triggerEvent(second, .touchUpInside)
  red(false, "after release")
  triggerEvent(second, .touchDown)
  session.retireMotion(entry)
  red(false, "after removal")
  session.syncMotionApply([entry])
  triggerEvent(second, .touchDown)
  MotionHost.attached(to: session)?.resetRecycled(entry, second, on: session)
  red(false, "after recycling")
  for id in [pie, entry, row] {
    session.retireMotion(id)
    session.views.removeValue(forKey: id)?.removeFromSuperview()
    snap.nodes[id] = nil
    snap.pressFeedback[id] = nil
    snap.parents[id] = nil
  }
}
