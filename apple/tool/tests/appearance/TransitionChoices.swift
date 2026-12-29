import UIKit

struct Revision {
  let raw: Bool
}

func exact_revision_still(_ raw: Bool) -> Bool { raw }

extension SessionView {
  func checkTransitions(_ snapshot: Snapshot, _ check: (Bool, String) -> Void) {
    checkVoice(snapshot, check)
    checkBackdrop(snapshot, check)
    checkHeightPivot(snapshot, check)
  }

  /// A box half as large again, with its origin at the top left corner and a transition of its
  /// height alone. The corner stays in place.
  private func checkHeightPivot(_ snapshot: Snapshot, _ check: (Bool, String) -> Void) {
    let id: UInt32 = 89
    let box = UIView()
    let below = UIView()
    addSubview(below)
    defer { below.removeFromSuperview() }
    let layer = box.layer
    below.layer.speed = 0
    layer.speed = 0
    layer.timeOffset = 10
    views[id + 1] = below
    views[id] = box
    addSubview(box)
    defer {
      views.removeValue(forKey: id + 1)
      retireTransform(id)
      views.removeValue(forKey: id)
      snapshot.transform = nil
      box.removeFromSuperview()
    }
    let presenter = TransformHost.ensure(on: self)
    var row = ExactSceneTransform()
    row.node = id
    row.transitions = 8 | 32
    row.height_timing.duration = 0.4
    (row.scale, row.scale_y) = (1.5, 1.5)
    func size(_ width: CGFloat, _ height: CGFloat, hold: Double = 0) {
      below.layer.timeOffset = layer.timeOffset
      rememberPlacement(self, id, self.layer)
      rememberPlacement(self, id + 1, self.layer)
      below.frame = CGRect(x: 0, y: height + 8, width: width, height: 20)
      presenter.sync(id + 1, on: self)
      box.bounds.size = CGSize(width: width, height: height)
      box.center = CGPoint(x: width / 2, y: height / 2)
      (row.tx, row.ty) = (Float(width) * (row.scale - 1) / 2, 0)
      row.ty_pct = (row.scale_y - 1) * 50
      snapshot.transform = row
      presenter.sync(id, on: self)
      presenter.finish(in: self)
      layer.timeOffset += hold
      below.layer.timeOffset = layer.timeOffset
      CATransaction.flush()
    }
    func sample(_ elapsed: Double, _ height: CGFloat, _ label: String) {
      layer.timeOffset += elapsed
      below.layer.timeOffset = layer.timeOffset
      CATransaction.flush()
      let live = layer.presentation() ?? layer
      let (shown, move) = (live.bounds.height, live.transform.m42)
      let top = live.position.y + move - shown * CGFloat(row.scale_y) / 2
      let gap = (below.layer.presentation() ?? below.layer).frame.minY - shown
      check(abs(gap - 8) < 0.5, "\(label) gap is \(gap)")
      check(
        abs(shown - height) < 0.5 && abs(top) < 0.5,
        "\(label) a box \(height) high shows \(shown) and its corner at \(top)")
    }
    size(240, 80)
    sample(0, 80, "at rest")
    size(200, 160)
    check(
      layer.animation(forKey: "exact.transform.translation.x") == nil,
      "the pivot of a new width took the clock of the height")
    sample(0, 80, "at the start")
    sample(0.2, 120, "half way")
    size(200, 80)
    sample(0, 120, "turning back")
    sample(0.1, 100, "half way back")
    sample(0.11, 80, "back")
    (row.scale, row.scale_y) = (2, 2)
    size(200, 160)
    sample(0, 80, "instant scale")
    sample(0.2, 120, "scaled halfway")
    sample(0.21, 160, "scaled at rest")

    // With scale unchanged, its pivot follows height even if the transaction commits late.
    row.transitions |= 1
    row.scale_timing.duration = 1
    size(200, 160)
    size(200, 80, hold: 0.1)
    sample(0, 140, "late resize commit")
    sample(0.1, 120, "shrinking")
    size(200, 160, hold: 0.05)
    sample(0, 130, "late reversal")
  }

  private func checkBackdrop(_ snapshot: Snapshot, _ check: (Bool, String) -> Void) {
    let id: UInt32 = 91
    final class Editor: UITextView {
      override func layoutSubviews() {
        super.layoutSubviews()
        layoutTextMaterial(self)
      }
    }
    let editor = Editor(frame: CGRect(x: 10, y: 20, width: 160, height: 40))
    editor.text = String(repeating: "Line\n", count: 20)
    let layer = editor.layer
    layer.speed = 0
    layer.timeOffset = 10
    addSubview(editor)
    views[id] = editor
    snapshot.nodesMap[id] = ExactSceneNode()
    snapshot.nodesMap[id]?.node = id
    defer {
      retireTransform(id)
      retireMaterialView(id, editor)
      views[id] = nil
      snapshot.nodesMap[id] = nil
      snapshot.transform = nil
      snapshot.material = nil
      editor.removeFromSuperview()
    }
    var material = ExactSceneMaterial()
    material.node = id
    material.material = 16
    snapshot.material = material
    var row = ExactSceneTransform()
    row.node = id
    row.transitions = 1 | 2 | 16
    row.layout_timing.duration = 1
    row.height_timing.duration = 1
    row.scale_timing.duration = 1
    row.opacity_timing.duration = 1
    let presenter = TransformHost.ensure(on: self)
    func resize(_ width: CGFloat, _ height: CGFloat, scale: Float = 1) {
      (row.scale, row.scale_y) = (scale, scale)
      editor.bounds.size = CGSize(width: width, height: height)
      layer.opacity = scale
      snapshot.transform = row
      syncMaterialFace(id)
      presenter.sync(id, on: self)
      presenter.finish(in: self)
      CATransaction.flush()
    }
    var backdrop: CALayer? {
      editor.subviews.first { ($0 as? UIVisualEffectView)?.contentView.tag == Int(id) }?.layer
    }
    func sample(_ elapsed: Double, _ width: CGFloat, _ height: CGFloat, _ label: String) {
      layer.timeOffset += elapsed
      CATransaction.flush()
      guard let face = layer.presentation(), let effect = backdrop?.presentation() else {
        return check(false, "\(label) lost the material")
      }
      check(
        abs(face.bounds.width - width) < 1 && abs(face.bounds.height - height) < 1
          && abs(effect.bounds.width - width) < 1 && abs(effect.bounds.height - height) < 1
          && abs(effect.frame.minX - face.bounds.minX) < 1
          && abs(effect.frame.minY - face.bounds.minY) < 1,
        "\(label) material \(effect.frame) over \(face.bounds)")
    }
    resize(160, 40)
    editor.contentOffset.y = 42
    resize(160, 40)
    sample(0, 160, 40, "after scrolling")
    resize(240, 80, scale: 0.8)
    sample(0.5, 200, 60, "halfway")
    let origin = editor.bounds.minY
    editor.contentOffset.y = 68
    editor.layoutIfNeeded()
    check(editor.bounds.minY > origin, "the editor did not scroll during the resize")
    sample(0, 200, 60, "scroll during resize")
    check(
      backdrop?.animation(forKey: "exact.opacity") == nil
        && backdrop?.animation(forKey: "exact.transform.scale.x") == nil,
      "the material repeated its parent's fade or scale")
    resize(160, 40)
    sample(0.5, 180, 50, "reversal")
    let retired = backdrop
    snapshot.material = nil
    resize(160, 40)
    check(retired?.animation(forKey: "exact.bounds.size.width") == nil, "retired material grew")

    snapshot.material = material
    row.transitions = 8
    resize(160, 40)
    resize(160, 60)
    sample(0.5, 160, 50, "height")
    row.height_timing.curve = .max
    resize(160, 60)
    sample(0, 160, 60, "height disabled")

    row.transitions = 16
    snapshot.material = nil
    resize(160, 60)
    snapshot.material = material
    resize(240, 80)
    sample(0.25, 180, 65, "new")
    let outgoing = backdrop
    retireMaterialView(id, editor)
    snapshot.material?.material = 20
    resize(240, 80)
    check(outgoing !== backdrop, "the material was not replaced")
    sample(0, 180, 65, "replacement")
    sample(0.25, 200, 70, "halfway through replacement")
    check(outgoing?.animation(forKey: "exact.position.y") == nil, "old material kept moving")
    sample(0.6, 240, 80, "end")

    row.layout_timing.duration = 0
    row.layout_timing.delay = 1
    resize(160, 40)
    sample(0.5, 240, 80, "during delay")
    sample(0.6, 160, 40, "delayed step")
  }

  private func checkVoice(_ snapshot: Snapshot, _ check: (Bool, String) -> Void) {
    let id: UInt32 = 89
    let button = UIButton(frame: CGRect(x: 20, y: 120, width: 100, height: 44))
    button.setTitle("Voice", for: .normal)
    button.backgroundColor = .systemBlue
    let layer = button.layer
    layer.speed = 0
    layer.timeOffset = 10
    views[id] = button
    defer {
      retireTransform(id)
      views.removeValue(forKey: id)
      snapshot.transform = nil
      button.removeFromSuperview()
    }
    let presenter = TransformHost.ensure(on: self)
    var row = ExactSceneTransform()
    row.node = id
    row.transitions = 2
    row.scale = 1
    row.scale_y = 1
    func update(
      _ target: Float, _ seconds: Float, _ curve: UInt32, hold: Double = 0, commit: Bool = true
    ) {
      row.opacity_timing.duration = seconds
      row.opacity_timing.curve = curve
      snapshot.transform = row
      layer.opacity = target
      presenter.sync(id, on: self)
      presenter.finish(in: self)
      layer.timeOffset += hold
      if commit { CATransaction.flush() }
    }
    func sample(_ elapsed: Double, _ expected: Float, _ label: String) {
      layer.timeOffset += elapsed
      CATransaction.flush()
      let shown = layer.presentation()?.opacity ?? -1
      check(abs(shown - expected) < 0.015, "\(label) expected \(expected), displayed \(shown)")
    }
    // Both targets arrive before the first frame has a presentation layer.
    update(1, 0.5, 3, commit: false)
    update(0.5, 0.11, 0, commit: false)
    update(1, 0.5, 3, commit: false)
    check(layer.animation(forKey: "exact.opacity") == nil, "an unseen fade left a reversal")
    addSubview(button)
    sample(0, 1, "first visible frame")
    // Preparing the keyboard can hold the transaction longer than the fade.
    update(0.5, 0.11, 0, hold: 0.12)
    sample(0, 1, "press at commit")
    sample(-0.001, 1, "frame before press")
    sample(0.056, 0.75, "press")
    update(0.5, 0.5, 3)
    sample(0.0275, 0.625, "changed timing")
    update(0.5, 0, 0)
    sample(0, 0.625, "zero duration without a new target")
    sample(0.0275, 0.5, "pressed")
    update(1, 0.5, 3)
    sample(0.25, 0.8423, "release")
    sample(0.25, 1, "released")
    update(0.5, 0.11, 0)
    sample(0.055, 0.75, "before reversal")
    update(1, 0.5, 3)
    sample(0, 0.75, "reversal start")
    sample(0.125, 0.9212, "shortened release")
    update(1, 0, .max)
    sample(0, 1, "Reduce Motion cancels")
    update(0.5, 0, .max)
    sample(0, 0.5, "Reduce Motion tracks the target")
    update(1, 0.5, 3)
    sample(0.25, 0.8423, "release after Reduce Motion")
    sample(0.25, 1, "release complete")
    update(0.5, 0.11, 0)
    sample(0.055, 0.75, "half press")
    update(1, 0.5, 3, commit: false)
    update(0.5, 0.11, 0)
    sample(0.0275, 0.625, "reversal before commit")
    update(1, 0, .max)
    update(0.5, 0.11, 0)
    sample(0.055, 0.75, "half press after reset")
    update(1, 0.5, 3)
    sample(0.125, 0.9212, "first reversal")
    update(0.5, 0.11, 0)
    // The first reversal travelled 68.46% of half the distance.
    sample(0.04633, 0.7106, "second reversal")
    sample(0.04633, 0.5, "second reversal complete")
    row.opacity_timing.delay = 0.1
    update(1, 0.5, 3)
    sample(0.05, 0.5, "release delay")
    update(0.5, 0.11, 0)
    check(layer.animation(forKey: "exact.opacity") == nil, "reversal kept a delayed clock")
    let paint = CALayer()
    paint.speed = 0
    paint.timeOffset = 10
    let background = BackgroundTransition()
    background.configure(row.opacity_timing)
    func fill(_ color: UIColor) {
      paint.backgroundColor = color.cgColor
      background.painted(paint, reduced: false)
    }
    fill(.black)
    fill(.white)
    check(paint.animation(forKey: BackgroundTransition.key) != nil, "missing delayed color")
    fill(.black)
    check(
      paint.animation(forKey: BackgroundTransition.key) == nil, "an unseen color kept a clock")
    update(1, 0, 0)
    sample(-0.001, 0.5, "frame before delayed step")
    sample(0.051, 0.5, "during step delay")
    sample(0.051, 1, "after delayed step")
    row.opacity_timing.delay = 0
    update(0.5, 0.2, 0)
    sample(0.1, 0.75, "pick")
    sample(0.11, 0.5, "pick complete")
    update(1, 0.2, 0)
    sample(0.05, 0.625, "reset after pick")
    func restore(_ value: Float) {
      let end = beginMotionUpdate(self, Revision(raw: true))
      defer { end() }
      update(value, 0.2, 0)
    }
    restore(1)
    sample(0.05, 0.75, "unchanged target keeps its clock")
    restore(0.5)
    sample(0, 0.5, "restore interrupts reset")
    update(1, 0.2, 0)
    sample(0.1, 0.75, "reset after restore")
  }
}

typealias GestureSessionHost = GestureInput
@MainActor func exact_gesture_style_active(_ raw: GestureInput, _ id: UInt64, _: UInt32) -> Bool {
  raw.bridges[id]?.active == true
}

extension SessionView {
  func checkMotionResult(_ done: @escaping () -> Void) {
    let id: UInt32 = 89
    let card = UIView(frame: CGRect(x: 0, y: 0, width: 50, height: 40))
    views[id] = card
    addSubview(card)
    let presenter = TransformHost.ensure(on: self)
    var row = ExactSceneTransform()
    row.node = id
    row.transitions = 6
    row.scale = 1
    row.scale_y = 1
    row.translate_timing.curve = 5
    row.translate_timing.stiffness = 200
    row.translate_timing.damping = 20
    row.translate_timing.mass = 1
    func place(_ x: Float, _ seconds: Float) {
      beginMotionResults(self)
      row.tx = x
      row.translate_timing.duration = seconds
      row.opacity_timing.duration = seconds / 4
      snapshot?.transform = row
      card.layer.opacity = x == 0 ? 1 : 0.4
      presenter.sync(id, on: self)
      presenter.finish(in: self)
    }
    place(0, 0)
    place(80, 0.5)
    let results = MotionResults.of(self)
    let key = "exact.transform.translation.x"
    precondition(card.layer.animation(forKey: key) is CASpringAnimation)
    var answers = 0
    func record() -> Bool {
      answers += 1
      if answers == 4 {
        retireTransform(id)
        views.removeValue(forKey: id)
        snapshot?.transform = nil
        card.removeFromSuperview()
        done()
      }
      return true
    }
    results.follow(id) { _, finished in
      precondition(finished && card.layer.animation(forKey: key) == nil)
      precondition(card.layer.transform.m41 == 80)
      place(0, 0.5)
      results.follow(id) { _, finished in
        precondition(!finished)
        return record()
      }
      place(80, 0)
      results.follow(id) { _, finished in
        precondition(finished)
        return record()
      }
      // The engine runs the action for discarded tracks if no later update changed the card.
      place(0, 0.5)
      precondition(card.layer.animation(forKey: key) != nil)
      card.layer.removeAllAnimations()
      results.follow(id) { _, finished in
        precondition(!finished && card.layer.transform.m41 == 0)
        return record()
      }
      precondition(answers == 0)
      return record()
    }
  }
}
