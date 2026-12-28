import ExactAppModules

final class ActivityModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Chart.tag: Chart.factory { _, events in Chart(events: events) }]
  }
}

private final class Chart: LocalActivity_StudyChart {
  private let graph = StudyChart()
  override var view: ExactNativeView { graph }

  override func update(_ props: Props) {
    graph.show(
      props.heading, xTitle: props.xTitle, yTitle: props.yTitle,
      weeks: props.weeks.map { ($0.label, $0.days) })
  }
}
