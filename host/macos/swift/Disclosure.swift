import AppKit

/// A button that says whether the content it opens is shown.
class MacDisclosureBox: SceneBoxView {
  private var expanded: Bool?

  override func isAccessibilityExpanded() -> Bool { expanded == true }

  // AppKit offers the attribute of every view. Only a disclosure has it.
  override func isAccessibilitySelectorAllowed(_ selector: Selector) -> Bool {
    if selector == #selector(isAccessibilityExpanded) { return expanded != nil }
    return super.isAccessibilitySelectorAllowed(selector)
  }

  func applyExpanded(_ value: Bool?) {
    guard value != expanded else { return }
    let changed = value != nil && expanded != nil
    expanded = value
    if changed {
      NSAccessibility.post(element: self, notification: .init(rawValue: "AXExpandedChanged"))
    }
  }

  override func layout() {
    super.layout()
    if expanded != nil { layoutSectionIndicator(self) }
  }

  override func resetForRecycle(newId: UInt32) {
    super.resetForRecycle(newId: newId)
    clearSectionIndicator(self)
    expanded = nil
  }
}

private func layoutSectionIndicator(_: some NSView) {}
private func clearSectionIndicator(_: some NSView) {}
private func syncSectionIndicator(_: some NSView, _: Snapshot, _: Bool?) {}

private func macExpanded(_ snapshot: Snapshot, _ id: UInt32) -> Bool? {
  let authored: ExactSceneAuthored? = snapshot.row(id, .authored)
  let state = authored?.state ?? 0
  return state & macExpandedMask != 0 ? true : state & macCollapsedMask != 0 ? false : nil
}

@MainActor func syncMacDisclosure(_ view: SceneControlView, _ snapshot: Snapshot) {
  let expanded = macExpanded(snapshot, view.nodeId)
  view.applyExpanded(expanded)
  syncSectionIndicator(view, snapshot, expanded)
}

/// AppKit moves the focus out of a view that hides to the next control in the window. Content
/// that closes gives it to the button right before it, which opens the content again.
@MainActor func returnMacDisclosureFocus(_ host: SessionView, _ snapshot: Snapshot) {
  guard var node = host.activeFocusedMacNodeId() else { return }
  var target: UInt32?
  while let parent = UInt32(exactly: snapshot.parent(node)) {
    // Sections can close together, and only the summary of the outermost one still shows.
    if snapshot.displayNone(node) {
      let siblings = snapshot.children(parent)
      let button = siblings.firstIndex(of: node).flatMap { $0 > 0 ? siblings[$0 - 1] : nil }
      target = button.flatMap { macExpanded(snapshot, $0) == false ? $0 : nil }
    }
    node = parent
  }
  if let target { host.focusMacNodeById(target, notifyEngine: true) }
}
