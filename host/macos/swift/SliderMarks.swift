import AppKit

@MainActor func markMacSlider(_ range: SceneRangeView, _ row: ExactSceneFormControl?) {
  let slider = range.slider
  let track = range.bounds.width - slider.knobThickness
  let count = sliderMarkCount(range.host?.snapshot, row, track)
  if slider.numberOfTickMarks != count {
    slider.allowsTickMarkValuesOnly = false
    slider.numberOfTickMarks = count
  }
}

extension SessionView {
  func refreshSliderMarks(_ id: UInt32) {
    guard let range = views[id] as? SceneRangeView else { return }
    markMacSlider(range, snapshot?.row(id, .formcontrol))
  }
}

extension SceneRangeView {
  override func layout() {
    super.layout()
    markMacSlider(self, host?.snapshot?.row(nodeId, .formcontrol))
  }
}
