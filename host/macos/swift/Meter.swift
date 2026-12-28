import AppKit

// A new range can have the same fraction. Swift's regular revision scan omits sparse rows.
func withMeters(_ nodes: [UInt32], _ revision: Revision) -> [UInt32] {
  var result = nodes
  var node: UInt32 = 0
  var index = 0
  while exact_revision_meter(revision.raw, index, &node) {
    result.append(node)
    index += 1
  }
  return result
}

@MainActor func clearMacMeter(_ box: SceneBoxView) {
  guard box.axRole == .levelIndicator else { return }
  box.setAccessibilityMinValue(nil)
  box.setAccessibilityMaxValue(nil)
  box.setAccessibilityValue(nil)
  box.setAccessibilityValueDescription(nil)
}

@MainActor func syncMacMeter(
  _ box: SceneBoxView, _ snapshot: Snapshot, _ role: NSAccessibility.Role
) {
  guard role == .levelIndicator else {
    clearMacMeter(box)
    return
  }
  var low: Float = 0
  var high: Float = 0
  var value: Float = 0
  let hasRange = exact_snapshot_meter(snapshot.raw, box.nodeId, &low, &high, &value)
  box.setAccessibilityMinValue(hasRange ? low : nil)
  box.setAccessibilityMaxValue(hasRange ? high : nil)
  box.setAccessibilityValue(hasRange ? value : nil)
  let words = snapshot.text(box.nodeId)
  box.setAccessibilityValueDescription(words.isEmpty ? nil : words)
}
