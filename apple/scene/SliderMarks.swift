import Foundation

/// Both native tick counts put the first and last marks at the ends of the track.
func sliderMarkCount(_ scene: Snapshot?, _ form: ExactSceneFormControl?, _ track: CGFloat) -> Int {
  guard let scene, let form, form.max > form.min, track >= 8,
    let list = scene.suggestionList(for: form.node), !scene.inert(list)
  else { return 0 }
  let range = RangeSteps(form)
  var marks = Set<Double>()
  for id in scene.children(list) {
    guard let row = scene.node(id), row.flags & (SceneFlag.disabled | SceneFlag.authoredInert) == 0,
      let value = Double(scene.option(id).value.trimmingCharacters(in: .whitespacesAndNewlines)),
      value >= range.low, value <= range.high, abs(range.snapped(value) - value) < 1e-9
    else { continue }
    marks.insert(value)
    if CGFloat(marks.count - 1) * 8 > track { return 0 }
  }
  guard marks.count >= 2, marks.contains(range.low), marks.contains(range.high) else { return 0 }
  let stride = (range.high - range.low) / Double(marks.count - 1)
  for (i, value) in marks.sorted().enumerated() {
    if abs(value - (range.low + Double(i) * stride)) >= 1e-9 { return 0 }
  }
  return marks.count
}

// An option can change while the slider's own row stays the same.
@MainActor func refreshSliderLists(
  _ host: SessionView, _ scene: Snapshot, _ changed: Set<UInt32>, _ structural: Bool
) {
  func isList(_ id: UInt32) -> Bool {
    scene.node(id)?.kind == SceneKind.box.rawValue && !suggestion(scene, id).isEmpty
  }
  guard
    structural
      || changed.contains(where: { id in
        isList(id) || UInt32(exactly: scene.parent(id)).map(isList) == true
      })
  else { return }
  for id in host.views.keys
  where scene.node(id)?.kind == SceneKind.range.rawValue
    && !suggestion(scene, id).isEmpty
  {
    host.refreshSliderMarks(id)
  }
}
