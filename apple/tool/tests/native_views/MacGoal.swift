import AppKit
import ExactAppModules
import SwiftUI

@main
struct Check {
  @MainActor static func main() throws {
    _ = NSApplication.shared
    let window = NSWindow(
      contentRect: NSRect(x: 0, y: 0, width: 128, height: 64), styleMask: [.titled],
      backing: .buffered, defer: false)
    let events = ExactNativeEvents(
      emit: { _, _ in preconditionFailure() }, onIntrinsicSize: { _ in })
    let gauge = GoalGauge(events: events)
    let face = gauge.view
    face.frame = CGRect(x: 0, y: 0, width: 64, height: 64)
    window.contentView!.addSubview(face)
    window.orderFront(nil)
    defer { window.orderOut(nil) }

    func pixels(_ view: NSView) -> Data {
      let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds)!
      view.cacheDisplay(in: view.bounds, to: rep)
      return Data(bytes: rep.bitmapData!, count: rep.bytesPerRow * rep.pixelsHigh)
    }
    var seen = Set<Data>()
    for (count, icon) in [(6, false), (6, true), (0, false), (10, false)] {
      try gauge.setProps([
        "label": "Daily goal", "lower": "0", "upper": "10", "value": String(count),
        "center": icon ? "" : String(count), "symbol": icon ? "star.fill" : "",
      ])
      let reference = NSHostingView(
        rootView: Gauge(value: Double(count) / 10) {
          Text("Daily goal")
        } currentValueLabel: {
          if icon { Image(systemName: "star.fill") } else { Text(String(count)) }
        }.gaugeStyle(.accessoryCircularCapacity))
      reference.frame = face.frame.offsetBy(dx: 64, dy: 0)
      window.contentView!.addSubview(reference)
      window.layoutIfNeeded()
      window.display()
      let actual = pixels(face)
      precondition(actual == pixels(reference), "Gauge at \(count) with icon \(icon)")
      precondition(seen.insert(actual).inserted)
      reference.removeFromSuperview()
      precondition(gauge.view === face && face.isAccessibilityElement())
      precondition(face.accessibilityRole() == .levelIndicator)
      precondition(face.accessibilitySubrole()?.rawValue == "AXMeter")
      precondition(face.accessibilityLabel() == "Daily goal")
      precondition(face.accessibilityMinValue() as? Double == 0)
      precondition(face.accessibilityMaxValue() as? Double == 10)
      precondition(face.accessibilityValue() as? Double == Double(count))
      precondition(
        face.accessibilityValueDescription() == "\(count.formatted()) of \(10.formatted())")
      precondition(face.accessibilityChildren()?.isEmpty != false)
      precondition(!face.accessibilityPerformIncrement() && !face.accessibilityPerformDecrement())
    }

    func set(_ low: Int, _ value: Int) throws {
      try gauge.setProps([
        "label": "Daily goal", "lower": String(low), "upper": "10", "value": String(value),
        "center": "", "symbol": "",
      ])
    }
    try set(10, 6)
    precondition(face.isHidden)
    try set(12, 6)
    precondition(face.isHidden)
    for (input, expected) in [(1, 2), (6, 6), (11, 10)] {
      try set(2, input)
      precondition(!face.isHidden && face.accessibilityMinValue() as? Double == 2)
      precondition(face.accessibilityValue() as? Double == Double(expected))
      let spoken = "\(expected.formatted()), \(2.formatted()) to \(10.formatted())"
      precondition(face.accessibilityValueDescription() == spoken)
    }
  }
}
