import UIKit

final class SceneSlider: UISlider {
  weak var host: SessionView?
  var identity: (node: UInt32, generation: UInt32) = (0, 0)
  fileprivate var steps: RangeSteps?
  private var step: Float { steps.map { Float($0.step) } ?? 0 }
  fileprivate var lastValue: Float = 0

  struct Drag {
    let start: Float
    var sentInput = false
    var deferred = false
  }
  var drag: Drag?

  override init(frame: CGRect) {
    super.init(frame: frame)
    addTarget(self, action: #selector(begin), for: .touchDown)
    addTarget(self, action: #selector(moved), for: .valueChanged)
    addTarget(self, action: #selector(end), for: [.touchUpInside, .touchUpOutside])
    addTarget(self, action: #selector(cancel), for: .touchCancel)
  }

  required init?(coder: NSCoder) { preconditionFailure("create sliders programmatically") }

  override func tintColorDidChange() {
    super.tintColorDidChange()
    minimumTrackTintColor = tintColor
  }

  override var accessibilityTraits: UIAccessibilityTraits {
    get { super.accessibilityTraits.union(.adjustable) }
    set { super.accessibilityTraits = newValue }
  }

  override var accessibilityValue: String? {
    get {
      // A drag or an accessibility adjustment can be ahead of the displayed revision.
      let (id, generation) = identity
      guard linksSliderText(), let scene = host?.snapshot, scene.node(id)?.generation == generation,
        let form: ExactSceneFormControl = scene.row(id, .formcontrol),
        form.min == minimumValue, form.max == maximumValue, form.step == step,
        matchesLastValue(form.value)
      else { return String(lastValue) }
      let text = scene.text(id)
      return text.isEmpty ? String(lastValue) : text
    }
    set { super.accessibilityValue = newValue }
  }

  private func send(_ event: SceneNativeEvent) {
    let (id, generation) = identity
    guard isEnabled, let host, host.views[id] === self, let scene = host.snapshot,
      !scene.inert(id), let node = scene.node(id), node.generation == generation,
      node.flags & SceneFlag.disabled == 0, let target = scene.nativeTarget(id)
    else { return }
    host.nativeInput(target, event, value: String(lastValue))
  }

  override func accessibilityIncrement() { adjust(1) }
  override func accessibilityDecrement() { adjust(-1) }
  private func adjust(_ direction: Float) {
    guard isEnabled, isUserInteractionEnabled else { return }
    value += direction * (step > 0 ? step : (maximumValue - minimumValue) / 10)
    moved()
  }

  @available(iOS 26, *)
  fileprivate func fill(_ form: ExactSceneFormControl) {
    // UIKit takes the neutral value as a fraction of the track.
    let part = form.flags & 1 << 9 == 0 ? 0 : Float(form.flags >> 10) / Float(UInt32.max >> 10)
    // A slider whose configuration goes away takes no value from then on.
    guard part != trackConfiguration?.neutralValue ?? 0 else { return }
    trackConfiguration = TrackConfiguration(
      allowsTickValuesOnly: false, neutralValue: part, ticks: trackConfiguration?.ticks ?? [])
    redrawTrack()
  }

  override var semanticContentAttribute: UISemanticContentAttribute {
    didSet {
      if window != nil, semanticContentAttribute != oldValue { redrawTrack() }
    }
  }

  /// A slider on screen keeps its old fill until its style or its size changes.
  func redrawTrack() {
    guard #available(iOS 26, *) else { return }
    let style: UISlider.Style = linksSliderThumbless() ? sliderStyle : .default
    sliderStyle = style == .thumbless ? .default : .thumbless
    sliderStyle = style
  }

  @objc private func begin() { drag = Drag(start: lastValue) }

  fileprivate func syncThumb(_ form: ExactSceneFormControl) {
    guard linksSliderThumbless(), #available(iOS 26, *) else { return }
    let style: UISlider.Style = form.flags & (1 << 3) != 0 ? .thumbless : .default
    if sliderStyle != style { sliderStyle = style }
  }

  private func finishDrag() -> Drag? {
    let ended = drag
    drag = nil
    // The latest face can arrive before the scene echoes the last input.
    if linksSliderThumbless(), ended?.deferred == true,
      let scene = host?.snapshot, scene.node(identity.node)?.generation == identity.generation,
      let form: ExactSceneFormControl = scene.row(identity.node, .formcontrol)
    {
      syncThumb(form)
    }
    host?.refreshSliderMarks(identity.node)
    return ended
  }

  private func matchesLastValue(_ x: Float) -> Bool {
    guard let steps else { return x == lastValue }
    return steps.tick(x) == steps.tick(lastValue)
  }

  @objc private func moved() {
    if isTracking && drag == nil { begin() }
    var next = steps?.snapped(value) ?? value
    if let limits = sliderLimits(host?.snapshot, identity.node) {
      next = limits.min > limits.max ? lastValue : min(limits.max, max(limits.min, next))
    }
    if steps != nil || next != value {
      // UIKit can read back a different Float even after setting the exact maximum.
      value = next
    }
    guard !matchesLastValue(next) else { return }
    lastValue = next
    drag?.sentInput = true
    let discrete = drag == nil
    send(.controlinput)
    if discrete { send(.controlchange) }
  }

  @objc private func end() {
    guard let ended = finishDrag() else { return }
    if !matchesLastValue(ended.start) {
      send(.controlchange)
    } else if ended.deferred && !ended.sentInput {
      host?.syncSliderFace(identity.node)
    }
  }

  @objc private func cancel() {
    guard let start = finishDrag()?.start else { return }
    let changed = !matchesLastValue(start)
    value = start
    lastValue = start
    if changed { send(.controlinput) }
  }
}

extension SessionView {
  func syncSliderFace(_ id: UInt32) {
    guard let slider = views[id] as? SceneSlider, let snapshot, let node = snapshot.node(id),
      let form: ExactSceneFormControl = snapshot.row(id, .formcontrol)
    else { return }
    slider.host = self
    slider.isEnabled = node.flags & SceneFlag.disabled == 0
    if !slider.isEnabled || snapshot.inert(id) || slider.identity != (id, node.generation) {
      slider.drag = nil
    }
    slider.identity = (id, node.generation)
    slider.accessibilityLabel = snapshot.name(id)
    // Without a direction, UIKit mirrors a control under a language read from the right.
    slider.semanticContentAttribute =
      node.flags & SceneFlag.layoutRtl != 0 ? .forceRightToLeft : .forceLeftToRight
    slider.minimumTrackTintColor = slider.tintColor
    // While UIKit owns the thumb, an earlier input can still be coming back through the scene.
    guard slider.drag == nil else {
      slider.drag?.deferred = true
      return
    }
    slider.syncThumb(form)
    slider.minimumValue = form.min
    slider.maximumValue = form.max
    slider.steps = form.step > 0 ? RangeSteps(form) : nil
    if linksSliderNeutral(), #available(iOS 26, *) { slider.fill(form) }
    refreshSliderMarks(id)
    slider.value = form.value
    slider.lastValue = form.step > 0 ? form.value : slider.value
  }
}
