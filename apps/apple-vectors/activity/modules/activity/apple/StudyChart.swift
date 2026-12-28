import Accessibility

#if os(macOS)
  import AppKit
  typealias ChartView = NSView
#else
  import UIKit
  typealias ChartView = UIView
#endif

final class StudyChart: ChartView, @MainActor AXChart {
  var accessibilityChartDescriptor: AXChartDescriptor?
  private var values: [Double] = []

  func show(_ heading: String, xTitle: String, yTitle: String, weeks: [(String, Double)]) {
    values = weeks.map { $0.1 }
    let x = AXCategoricalDataAxisDescriptor(title: xTitle, categoryOrder: weeks.map { $0.0 })
    let y = AXNumericDataAxisDescriptor(title: yTitle, range: 0...7, gridlinePositions: []) {
      $0.formatted()
    }
    let series = AXDataSeriesDescriptor(
      name: yTitle, isContinuous: false,
      dataPoints: weeks.map { AXDataPoint(x: $0.0, y: $0.1) })
    accessibilityChartDescriptor = AXChartDescriptor(
      title: heading, summary: nil, xAxis: x, yAxis: y, series: [series])
    #if os(macOS)
      setAccessibilityElement(true)
      setAccessibilityRole(.image)
      setAccessibilityLabel(heading)
      needsDisplay = true
    #else
      isAccessibilityElement = true
      accessibilityTraits = .image
      accessibilityLabel = heading
      isOpaque = false
      setNeedsDisplay()
    #endif
  }

  override func draw(_ rect: CGRect) {
    guard !values.isEmpty else { return }
    let width = bounds.width / CGFloat(values.count)
    let height = bounds.height / 7
    #if os(macOS)
      let context = NSGraphicsContext.current!.cgContext
      let color = NSColor.controlAccentColor
    #else
      let context = UIGraphicsGetCurrentContext()!
      let color = UIColor.systemBlue
    #endif
    for (index, days) in values.enumerated() {
      for day in 0..<7 {
        let row = isFlippedChart ? 6 - day : day
        let cell = CGRect(
          x: CGFloat(index) * width, y: CGFloat(row) * height, width: width, height: height)
        context.setFillColor(color.withAlphaComponent(Double(day) < days ? 1 : 0.12).cgColor)
        context.fill(cell.insetBy(dx: 2, dy: 2))
      }
    }
  }

  private var isFlippedChart: Bool {
    #if os(macOS)
      isFlipped
    #else
      true
    #endif
  }
}
