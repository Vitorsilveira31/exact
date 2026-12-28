import ExactAppModules
import SwiftUI

final class GoalGaugeModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [GoalGauge.tag: GoalGauge.factory { _, events in GoalGauge(events: events) }]
  }
}

final class GoalGauge: LocalGoalGauge_GoalGauge {
  private let face = GoalFace()
  override var view: ExactNativeView { face }

  override func update(_ props: Props) {
    guard props.lower.isFinite, props.upper.isFinite, props.upper > props.lower,
      props.value.isFinite
    else {
      face.isHidden = true
      return
    }
    face.isHidden = false
    face.show(
      Ring(
        label: props.label, range: props.lower...props.upper,
        value: min(props.upper, max(props.lower, props.value)), center: props.center,
        symbol: props.symbol))
  }
}

struct Ring: View {
  let label: String
  let range: ClosedRange<Double>
  let value: Double
  let center, symbol: String

  var spoken: String {
    let upper = range.upperBound.formatted()
    if range.lowerBound == 0 { return "\(value.formatted()) of \(upper)" }
    return "\(value.formatted()), \(range.lowerBound.formatted()) to \(upper)"
  }

  var body: some View {
    Gauge(value: value, in: range) {
      Text(label)
    } currentValueLabel: {
      if symbol.isEmpty { Text(center) } else { Image(systemName: symbol) }
    }
    .gaugeStyle(.accessoryCircularCapacity)
    .accessibilityHidden(true)
  }
}
