import AppKit

/// The row holds a title, then a NUL and the text of `aria-description` if there is one.
private func advice(_ snapshot: Snapshot, _ id: UInt32) -> [String?] {
  macAdvice(snapshot, id)
    .split(separator: "\0", maxSplits: 1, omittingEmptySubsequences: false)
    .map { $0.isEmpty ? nil : String($0) }
}

func macAdvisoryTitle(_ snapshot: Snapshot, _ id: UInt32) -> String? {
  advice(snapshot, id)[0]
}

@MainActor func applyMacTitle(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32) {
  let texts = advice(snapshot, id)
  if view.toolTip != texts[0] {
    view.toolTip = texts[0]
    if view is SceneLinkTextView { MacInlineToolTips.changed(view) }
  }
  // A pointer shows the title alone. VoiceOver reads the description, or else the title.
  let help = texts.last ?? nil
  let control = macFocusTargetView(view)
  setHelp(view, help)
  if control !== view { setHelp(control, help) }
  if let cell = (control as? NSControl)?.cell { setHelp(cell, help) }
  applyMacAccessOptions(control, snapshot, id)
}

@MainActor private func setHelp(_ element: any NSAccessibilityProtocol, _ help: String?) {
  if element.accessibilityHelp() != help { element.setAccessibilityHelp(help) }
}
