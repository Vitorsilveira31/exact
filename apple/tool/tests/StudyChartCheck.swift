@main struct ChartCheck {
  @MainActor static func main() {
    let chart = StudyChart()
    let labels = ["Jan 5", "Jan 12", "Jan 19"]
    for values: [Double] in [[2, 0, 5], [2, 0, 4]] {
      chart.show("Étude", xTitle: "Semaine", yTitle: "Jours", weeks: Array(zip(labels, values)))
      let graph = chart.accessibilityChartDescriptor!
      let x = graph.xAxis as! AXCategoricalDataAxisDescriptor
      precondition(graph.title == "Étude" && x.title == "Semaine" && graph.yAxis?.title == "Jours")
      precondition(x.categoryOrder == labels && graph.series.count == 1)
      let points = graph.series[0].dataPoints
      precondition(points.map { $0.xValue.__category } == labels)
      precondition(points.map { $0.yValue!.__number } == values)
      precondition(chart.isAccessibilityElement() && chart.subviews.isEmpty)
    }
  }
}
