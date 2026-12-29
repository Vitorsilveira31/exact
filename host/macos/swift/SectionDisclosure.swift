import AppKit

/// Leave focus, activation and accessibility on the button that owns the heading.
private final class SectionIndicator: NSButton {
  override func hitTest(_ point: NSPoint) -> NSView? { nil }
  override var acceptsFirstResponder: Bool { false }
}

@MainActor func layoutSectionIndicator(_ view: NSView) {
  guard let arrow = view.subviews.first(where: { $0 is SectionIndicator }) else { return }
  let x =
    arrow.userInterfaceLayoutDirection == .rightToLeft ? 0 : view.bounds.width - arrow.frame.width
  arrow.setFrameOrigin(NSPoint(x: x, y: (view.bounds.height - arrow.frame.height) / 2))
}

@MainActor func syncSectionIndicator(
  _ view: SceneControlView, _ snapshot: Snapshot, _ expanded: Bool?
) {
  guard let expanded, let site: ExactSceneSite = snapshot.row(view.nodeId, .site),
    site.grouped_edges & (1 << 12) != 0
  else {
    clearSectionIndicator(view)
    return
  }
  let indicator =
    view.subviews.first { $0 is SectionIndicator } as? SectionIndicator
    ?? SectionIndicator()
  let rtl = (snapshot.node(view.nodeId)?.flags ?? 0) & SceneFlag.layoutRtl != 0
  let direction: NSUserInterfaceLayoutDirection = rtl ? .rightToLeft : .leftToRight
  if indicator.userInterfaceLayoutDirection != direction {
    indicator.userInterfaceLayoutDirection = direction
    view.needsLayout = true
  }
  if indicator.superview == nil {
    indicator.title = ""
    indicator.setButtonType(.onOff)
    indicator.bezelStyle = .disclosure
    indicator.setAccessibilityElement(false)
    indicator.sizeToFit()
    view.addSubview(indicator)
    view.needsLayout = true
  }
  indicator.state = expanded ? .on : .off
}

@MainActor func clearSectionIndicator(_ view: NSView) {
  view.subviews.first { $0 is SectionIndicator }?.removeFromSuperview()
}
