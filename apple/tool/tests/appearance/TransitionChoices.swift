import UIKit

struct Revision {
  let raw: Bool
}

func exact_revision_still(_ raw: Bool) -> Bool { raw }

extension SessionView {
  func checkTransitions(_ snapshot: Snapshot, _ check: (Bool, String) -> Void) {
    checkVoice(snapshot, check)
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
    func size(_ width: CGFloat, _ height: CGFloat) {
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
    addSubview(button)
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
    func update(_ target: Float, _ seconds: Float, _ curve: UInt32) {
      row.opacity_timing.duration = seconds
      row.opacity_timing.curve = curve
      snapshot.transform = row
      layer.opacity = target
      presenter.sync(id, on: self)
      presenter.finish(in: self)
      CATransaction.flush()
    }
    func sample(_ elapsed: Double, _ expected: Float, _ label: String) {
      layer.timeOffset += elapsed
      CATransaction.flush()
      let shown = layer.presentation()?.opacity ?? -1
      check(abs(shown - expected) < 0.015, "\(label) expected \(expected), displayed \(shown)")
    }
    update(1, 0.5, 3)
    update(0.5, 0.11, 0)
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
