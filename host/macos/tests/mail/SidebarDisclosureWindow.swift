extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView? { find(name).flatMap { host.views[$0] } }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError("waiting for \(label), \(host.testIds)") }
        window.layoutIfNeeded()
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func press(_ name: String) {
      guard let id = find(name), host.performAccessiblePress(id) else {
        fatalError("cannot press \(name)")
      }
    }
    func check(_ name: String, _ expanded: Bool) {
      guard let button = view(name) as? SceneControlView, button.isAccessibilityElement(),
        button.isAccessibilityExpanded() == expanded,
        button.accessibilityLabel() == name.capitalized
      else {
        fatalError(
          "incorrect accessible heading \(name), expected expanded \(expanded), got \(String(describing: view(name)))"
        )
      }
      window.layoutIfNeeded()
      let indicators = button.subviews.compactMap { $0 as? NSButton }
      guard indicators.count == 1, !indicators[0].isAccessibilityElement(),
        indicators[0].state == (expanded ? .on : .off), indicators[0].frame.width > 0
      else { fatalError("incorrect disclosure accessory \(name) \(indicators)") }
      let arrow = indicators[0]
      let rtl = name == "recent"
      guard (arrow.frame.midX < button.bounds.midX) == rtl,
        arrow.userInterfaceLayoutDirection == (rtl ? .rightToLeft : .leftToRight)
      else { fatalError("wrong edge for \(name) at \(arrow.frame)") }
      let point = arrow.convert(NSPoint(x: arrow.bounds.midX, y: arrow.bounds.midY), to: nil)
      host.updatePointerTarget(windowPoint: point)
      guard button.bounds.contains(arrow.frame), button.bounds.width > 150,
        host.currentCursor === NSCursor.pointingHand
      else {
        fatalError(
          "heading \(name) at \(button.frame) with indicator \(arrow.frame), hit \(String(describing: host.contentHit(at: point)))"
        )
      }
    }
    window.setContentSize(NSSize(width: 1050, height: 680))
    until("library") { view("birds")?.window === window && host.bounds.width == 1050 }
    press("birds")
    until("deck") { view("detail") != nil }
    let visit = host.snapshot!.entries.last!.visit
    let detail = view("detail")!
    for width: CGFloat in [1050, 540, 1050] {
      window.setContentSize(NSSize(width: width, height: 680))
      let folded = width < 800
      until("resize") {
        host.snapshot?.entries.map(\.column) == [0, folded ? 0 : 1]
          && (view("compact-favorites") != nil) == folded
      }
      for (name, row, expanded) in [
        ("favorites", "birds", false), ("recent", "trees", false),
        ("favorites", "birds", true), ("recent", "trees", true),
      ] {
        // In a folded split the primary is inert. Change the same state from the detail.
        press(folded ? "compact-\(name)" : name)
        until(name) { (view(row) != nil) == expanded }
        if !folded {
          check("favorites", view("birds") != nil)
          check("recent", view("trees") != nil)
        }
        guard view("detail") === detail, host.snapshot!.entries.last!.visit == visit else {
          fatalError("changing \(name) changed the deck visit")
        }
        if !folded, let birds = view("birds"), !birds.isAccessibilitySelected() {
          fatalError("lost selection after changing \(name)")
        }
      }
    }
    let heading = view("favorites") as! SceneControlView
    syncSectionIndicator(heading, host.snapshot!, nil)
    guard !heading.subviews.contains(where: { $0 is NSButton }) else {
      fatalError("indicator survived removal of aria-expanded")
    }
  }
}
