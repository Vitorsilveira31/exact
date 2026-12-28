import UIKit

extension SceneSlider {
  override func layoutSubviews() {
    refreshMarks()
    super.layoutSubviews()
  }

  func refreshMarks() {
    guard #available(iOS 26, *), drag == nil, let scene = host?.snapshot,
      scene.node(identity.node)?.generation == identity.generation,
      let row: ExactSceneFormControl = scene.row(identity.node, .formcontrol),
      row.min == minimumValue, row.max == maximumValue
    else { return }
    let track = trackRect(forBounds: bounds)
    let thumb = thumbRect(forBounds: bounds, trackRect: track, value: value)
    let count = sliderMarkCount(scene, row, track.width - thumb.width)
    guard count != trackConfiguration?.ticks.count ?? 0 else { return }
    let position = value
    let neutral = trackConfiguration?.neutralValue ?? 0
    trackConfiguration =
      count == 0
      ? TrackConfiguration(allowsTickValuesOnly: false, neutralValue: neutral, ticks: [])
      : TrackConfiguration(allowsTickValuesOnly: false, neutralValue: neutral, numberOfTicks: count)
    redrawTrack()
    value = position
  }
}

extension SessionView {
  func refreshSliderMarks(_ id: UInt32) {
    (views[id] as? SceneSlider)?.refreshMarks()
  }
}
