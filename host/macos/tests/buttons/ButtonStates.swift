extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    // A release build drops the message of `precondition`.
    func check(_ passed: Bool, _ message: String) {
      if !passed { fatalError(message) }
    }
    func view(_ name: String) -> NSView {
      guard let id = host.testIds.first(where: { $0.value == name })?.key,
        let view = host.views[id]
      else { fatalError("missing \(name)") }
      return view
    }
    func spinner(_ view: NSView) -> NSProgressIndicator? {
      view as? NSProgressIndicator ?? view.subviews.lazy.compactMap(spinner).first
    }
    func toolbarButton() -> NSButton {
      let items = window.toolbar?.items.compactMap { $0.view as? NSButton } ?? []
      guard let button = items.first(where: { $0.accessibilityLabel() == "Keep" }) else {
        fatalError("no Keep in the toolbar")
      }
      return button
    }
    func says(_ step: String, _ values: [String?]) {
      window.layoutIfNeeded()
      let views = [view("save"), view("refresh"), toolbarButton()]
      let busy = values[0] != nil
      let labels = views.map { $0.accessibilityLabel() }
      check(labels == ["Save", "Refresh", "Keep"], "\(step): \(labels)")
      let words = views.map { $0.accessibilityValue() as? String }
      check(words == values, "\(step): \(words)")
      check(view("save").isAccessibilityEnabled() == !busy, "\(step): enabled")
      for view in views {
        guard let spinner = spinner(view) else {
          check(!busy, "\(step): no spinner")
          continue
        }
        check(busy, "\(step): a spinner is left")
        let place = spinner.convert(spinner.bounds, to: view)
        check(view.bounds.contains(place), "\(step): \(place) is outside \(view.bounds)")
      }
    }
    let idle: [String?] = [nil, nil, nil]
    let busy = ["Saving", NSAccessibility.Role.busyIndicator.description(with: nil), "Storing"]
    says("before", idle)
    let height = view("save").frame.height
    check(view("save").accessibilityPerformPress(), "Save takes no press")
    says("busy", busy)
    guard let refresh = view("refresh") as? SceneControlView else { fatalError("no Refresh") }
    refresh.clearNativeButton()
    check(refresh.accessibilityValue() == nil, "a removed spinner kept its value")
    check(view("save").frame.height == height, "the spinner changed the height")
    check(!view("save").accessibilityPerformPress(), "a disabled button was pressed")
    check(view("refresh").accessibilityPerformPress(), "Refresh takes no press")
    says("the symbols are back", idle)
    check(view("save").accessibilityPerformPress(), "Save takes no press")
    toolbarButton().performClick(nil)
    says("a spinner in the toolbar takes a click", idle)

    func face(_ name: String) -> MacButtonFace {
      guard let face = view(name).subviews.compactMap({ $0 as? MacButtonFace }).first else {
        fatalError("\(name) is no native button")
      }
      return face
    }
    /// The title and the symbol of a right-to-left button stand where a mirror shows those of
    /// the same button in a left-to-right column.
    func mirrors(_ name: String) -> Bool {
      func places(_ face: MacButtonFace) -> [NSRect] {
        [face.cell.titleRect(forBounds: face.bounds), face.cell.imageRect(forBounds: face.bounds)]
      }
      let (ltr, rtl) = (face("ltr-\(name)"), face("rtl-\(name)"))
      return zip(places(ltr), places(rtl)).allSatisfy {
        $0.isEmpty ? $1.isEmpty : abs($0.minX - (rtl.bounds.width - $1.maxX)) <= 1
      }
    }
    /// Whether the middle of a chevron lies to the right of its upper end.
    func pointsRight(_ name: String) -> Bool {
      let face = face(name)
      let place = face.cell.imageRect(forBounds: face.bounds).insetBy(dx: -2, dy: 0)
      let picture = face.bitmapImageRepForCachingDisplay(in: place)!
      face.cacheDisplay(in: place, to: picture)
      // The pixel of each row that differs most from the one beside the symbol.
      let ends = (0..<picture.pixelsHigh).compactMap { y -> Int? in
        let row = (0..<picture.pixelsWide).map { x in
          let colour = picture.colorAt(x: x, y: y)!
          return (colour.alphaComponent, colour.alphaComponent * colour.brightnessComponent)
        }
        let contrast = row.map { max(abs($0.0 - row[0].0), abs($0.1 - row[0].1)) }
        return contrast.max()! > 0.4 ? contrast.firstIndex(of: contrast.max()!) : nil
      }
      check(ends.count > 4, "\(name) shows no symbol: \(ends)")
      return ends[ends.count / 2] > ends[0]
    }
    let plain = face("ltr-plain")
    let title = plain.cell.titleRect(forBounds: plain.bounds)
    check(abs(title.midX - plain.bounds.midX) <= 1, "a title is in the middle: \(title)")
    for name in ["plain", "start", "next"] { check(mirrors(name), "\(name) is not mirrored") }
    check(pointsRight("ltr-next") && !pointsRight("rtl-next"), "a chevron points along its line")
    // Without the direction of the cell or of its image, the same checks fail.
    face("rtl-start").cell.userInterfaceLayoutDirection = .leftToRight
    check(!mirrors("start"), "a symbol at the wrong side passes")
    face("rtl-next").cell.image = face("ltr-next").cell.image
    face("rtl-next").invalidateDisplay()
    check(pointsRight("rtl-next"), "a chevron that points back passes")

    func hitAbove(_ name: String) -> NSView? {
      let view = view(name)
      let y = view.isFlipped ? -6 : view.bounds.height + 6
      return host.contentHit(at: view.convert(NSPoint(x: 14, y: y), to: nil))
    }
    check(hitAbove("clear") === view("clear"), "the slop of Clear takes no click")
    check(hitAbove("share") !== view("share"), "Share has no slop")
  }
}
