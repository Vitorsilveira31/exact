import AppKit
import SwiftUI

final class GoalFace: NSView {
  func show(_ ring: Ring) {
    if let content = subviews.first as? NSHostingView<Ring> {
      content.rootView = ring
    } else {
      let content = NSHostingView(rootView: ring)
      content.sizingOptions = []
      content.frame = bounds
      content.autoresizingMask = [.width, .height]
      addSubview(content)
      setAccessibilityElement(true)
      setAccessibilityRole(.levelIndicator)
      setAccessibilitySubrole(.init(rawValue: "AXMeter"))
      setAccessibilityChildren([])
    }
    setAccessibilityLabel(ring.label)
    setAccessibilityMinValue(ring.range.lowerBound)
    setAccessibilityMaxValue(ring.range.upperBound)
    setAccessibilityValue(ring.value)
    setAccessibilityValueDescription(ring.spoken)
  }
}
