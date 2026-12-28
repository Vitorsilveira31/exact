import AppKit

/// The advice of an element, the names that Voice Control takes for it, a point that only UIKit
/// reads, and the value of a button. U+0001 stands between them.
private func parts(_ snapshot: Snapshot, _ id: UInt32) -> [Substring] {
  snapshot.sideText(id, .advisorytitle)
    .split(separator: "\u{1}", maxSplits: 3, omittingEmptySubsequences: false)
}

func macAdvice(_ snapshot: Snapshot, _ id: UInt32) -> String { String(parts(snapshot, id)[0]) }

/// Gives VoiceOver and Voice Control what an author wrote, on each object that stands for the
/// control.
@MainActor func applyMacAccessOptions(_ control: NSView, _ snapshot: Snapshot, _ id: UInt32) {
  let options = parts(snapshot, id).dropFirst()
  // The words of a spinner stay until it stops.
  if let value = options.dropFirst(2).first, (control as? SceneControlView)?.showsSpinner != true {
    control.setAccessibilityValue(value.isEmpty ? nil : String(value))
  }
  guard #available(macOS 14, *) else { return }
  let names = options.first?.split(separator: "\n").compactMap(\.removingPercentEncoding)
  let cell: (any NSAccessibilityProtocol)? = (control as? NSControl)?.cell
  for element in [control, cell].compactMap({ $0 })
  where element.accessibilityUserInputLabels() ?? [] != names ?? [] {
    element.setAccessibilityUserInputLabels(names)
  }
}
