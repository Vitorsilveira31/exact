@MainActor private var toolTips: [(view: NSView, tag: NSView.ToolTipTag, rect: NSRect)] = []
@MainActor private var ringUpdates: [(link: NSView, mask: NSRect)] = []

extension NSView {
  @objc fileprivate dynamic func recordToolTip(
    _ rect: NSRect, owner: Any, userData: UnsafeMutableRawPointer?
  ) -> ToolTipTag {
    let tag = recordToolTip(rect, owner: owner, userData: userData)
    if self is SceneTextView { toolTips.append((self, tag, rect)) }
    return tag
  }

  @objc fileprivate dynamic func forgetToolTip(_ tag: ToolTipTag) {
    forgetToolTip(tag)
    toolTips.removeAll { $0.view === self && $0.tag == tag }
  }

  @objc fileprivate dynamic func recordRingUpdate() {
    if self is SceneLinkTextView { ringUpdates.append((self, focusRingMaskBounds)) }
    recordRingUpdate()
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    for (original, recording) in [
      (#selector(NSView.addToolTip(_:owner:userData:)), #selector(NSView.recordToolTip)),
      (#selector(NSView.removeToolTip(_:)), #selector(NSView.forgetToolTip)),
      (#selector(NSView.noteFocusRingMaskChanged), #selector(NSView.recordRingUpdate)),
    ] {
      method_exchangeImplementations(
        class_getInstanceMethod(NSView.self, original)!,
        class_getInstanceMethod(NSView.self, recording)!)
    }
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing pointer window or wrong engine")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(15)
      while !ready() {
        if Date() > deadline {
          fatalError(
            "waiting for \(label), observed \(text("observed")), log \(text("log")), got \(text("sample")) and \(text("counts")) and \(text("edges")), pan \(text("pan-state")), press \(text("detail")), local \(text("local"))"
          )
        }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    until("divider") { find("divider") != nil }
    if !window.isKeyWindow { window.becomeKey() }
    guard let strip = host.views[find("divider")!] else { fatalError("divider has no hit surface") }
    do {
      let guide = host.views[find("guide")!]!
      let down = NSEvent.mouseEvent(
        with: .leftMouseDown, location: guide.convert(NSPoint(x: 10, y: 8), to: nil),
        modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime,
        windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: 1, pressure: 1)!
      guard let link = host.contentHit(at: down.locationInWindow) as? MacLinkControl,
        !host.routePointer(down, from: window)
      else { fatalError("the link lost its drag to a pointer listener") }
      var visits: [String] = []
      host.externalLinks.open = { url in
        visits.append(url.absoluteString)
        return true
      }
      link.mouseDown(with: down)
      let up = NSEvent.mouseEvent(
        with: .leftMouseUp, location: down.locationInWindow, modifierFlags: [],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, eventNumber: 2, clickCount: 1, pressure: 0)!
      precondition(!host.routePointer(up, from: window))
      link.mouseUp(with: up)
      until("one link activation") { visits == ["https://example.org/guide"] }
      precondition(!host.routePointer(down, from: window))
      link.mouseDown(with: down)
      let lift = NSPoint(x: down.locationInWindow.x + 5, y: down.locationInWindow.y)
      let drag = NSEvent.mouseEvent(
        with: .leftMouseDragged, location: lift, modifierFlags: [],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, eventNumber: 3, clickCount: 1, pressure: 1)!
      precondition(!host.routePointer(drag, from: window))
      guard let item = link.takeLinkDrag(at: lift)?.item as? NSPasteboardItem,
        item.string(forType: .URL) == "https://example.org/guide"
      else { fatalError("missing link drag item") }
    }
    func point(_ x: CGFloat, _ y: CGFloat = 25) -> NSPoint {
      host.convert(NSPoint(x: x, y: y), to: nil)
    }
    func send(
      _ type: NSEvent.EventType, _ x: CGFloat, _ flags: NSEvent.ModifierFlags = [], y: CGFloat = 25,
      at time: TimeInterval = ProcessInfo.processInfo.systemUptime
    ) {
      window.sendEvent(
        NSEvent.mouseEvent(
          with: type, location: point(x, y), modifierFlags: flags,
          timestamp: time, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseUp ? 0 : 0.5)!)
    }
    guard let thumb = host.views[find("thumb")!] as? SceneBoxView, thumb.pointerTarget.listens
    else { fatalError("a layout pan alone must accept a drag") }

    func midpoint(_ view: NSView) -> NSPoint {
      view.convert(NSPoint(x: view.bounds.midX, y: view.bounds.midY), to: host)
    }
    @discardableResult
    func checkCursor(_ name: String, _ x: CGFloat, _ expected: NSCursor, y: CGFloat? = nil)
      -> NSPoint
    {
      let view = host.views[find(name)!]!
      let p = view.convert(NSPoint(x: x, y: y ?? view.bounds.midY), to: nil)
      NSCursor.crosshair.push()
      defer { NSCursor.pop() }
      host.cursorUpdate(
        with: NSEvent.enterExitEvent(
          with: .cursorUpdate, location: p, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 2, trackingNumber: 0, userData: nil)!)
      guard NSCursor.current == expected, host.currentCursor == expected else {
        fatalError("wrong cursor over \(name) at \(x): \(NSCursor.current)")
      }
      return p
    }
    func click(_ name: String, drift: CGFloat = 0, over end: String? = nil) {
      let start = midpoint(host.views[find(name)!]!)
      let finish =
        end.map { midpoint(host.views[find($0)!]!) }
        ?? NSPoint(x: start.x + drift, y: start.y)
      send(.leftMouseDown, start.x, y: start.y)
      if drift != 0 { send(.leftMouseDragged, finish.x, y: finish.y) }
      send(.leftMouseUp, finish.x, y: finish.y)
    }
    let save = host.views[find("save")!] as! SceneControlView
    let savePoint = midpoint(save)
    let away = midpoint(host.views[find("lift")!]!)
    send(.leftMouseDown, savePoint.x, y: savePoint.y)
    precondition(save.pressed)
    send(.leftMouseDragged, away.x, y: away.y)
    let stuck = save.pressed
    send(.leftMouseUp, away.x, y: away.y)
    click("save")
    click("watch", drift: 5)
    click("watch", over: "lift")
    click("save")
    until("link, nested releases and drift, button stuck outside = \(stuck)") {
      text("observed") == "XYXYDMLUDUCdDuUPdDLuUDUC" && !stuck
    }
    checkCursor("inbox", 8, .crosshair)
    checkCursor("box", 8, .pointingHand)
    checkCursor("link", 8, .pointingHand)
    let besideLink = checkCursor("paragraph", 95, .arrow)
    let overLink = checkCursor("paragraph", 8, .pointingHand)
    guard let link = host.contentHit(at: overLink), link === host.views[find("inline")!]
    else { fatalError("the inline cursor and press must target the same link") }
    checkCursor("wrapped", 8, .pointingHand, y: 8)
    checkCursor("wrapped", 8, .pointingHand, y: 24)
    checkCursor("wrapped", 68, .arrow, y: 24)
    // Read the title at each point of a line, as AppKit does while the pointer rests there.
    func titles(_ name: String, y: CGFloat = 8) -> [String] {
      let view = host.views[find(name)!]! as! SceneTextView
      view.layoutSubtreeIfNeeded()
      return stride(from: 0.5, to: view.bounds.width, by: 1).map { x in
        let point = NSPoint(x: x, y: y)
        let tips = toolTips.filter { $0.view === view && $0.rect.contains(point) }
        precondition(tips.count < 2, "overlapping tooltips in \(name)")
        guard let tag = tips.first?.tag else { return "" }
        return view.view(view, stringForToolTip: tag, point: point, userData: nil)
      }
    }
    // The window can lay out these lines before it runs this test and its recorder.
    let titled = ["paragraph", "wrapped", "cut", "broken", "held", "shifted", "unlinked"]
    for name in titled { host.views[find(name)!]!.needsLayout = true }
    let details = titles("paragraph")
    guard details[8] == "All details", details[95].isEmpty,
      (titles("wrapped") + titles("wrapped", y: 24) + titles("held")).allSatisfy(\.isEmpty)
    else { fatalError("wrong inline tooltip \(details)") }
    // The line shows "Open a long me…". The other link is behind the ellipsis.
    let cut = titles("cut")
    let letters = cut.indices.filter { cut[$0] == "A long message" }
    guard !cut.contains("Another one"), letters.count == letters.last! - letters.first! + 1,
      (33...40).contains(letters.first!), (80...90).contains(letters.last!)
    else { fatalError("wrong tooltip in a shortened line \(cut)") }
    // The area ends with the word before a hard break, not at the end of the line.
    let broken = titles("broken")
    guard broken[8] == "Read it", (24...44).contains(broken.lastIndex(of: "Read it")!)
    else { fatalError("wrong tooltip before a hard break \(broken)") }
    let more = titles("shifted")
    guard titles("unlinked")[8] == "An old title" else { fatalError("no tooltip on the old link") }

    func checkRotation(_ name: String, _ direction: CGFloat) {
      guard let id = find(name), let view = host.views[id], let snapshot = host.snapshot else {
        fatalError("missing rotated control")
      }
      let (parent, layout, _, _) = host.placement(id, in: snapshot)
      let mid = CGPoint(x: view.bounds.midX, y: view.bounds.midY)
      let centre = view.convert(mid, to: parent)
      let tip = view.convert(CGPoint(x: mid.x + 15, y: mid.y), to: parent)
      guard abs(centre.x - layout.midX) < 0.5, abs(centre.y - layout.midY) < 0.5,
        abs(tip.x - centre.x) < 0.5, abs(tip.y - centre.y - direction * 15) < 0.5,
        view.hitTest(tip) != nil, !placeMacView(view, layout, id, snapshot)
      else {
        fatalError("wrong rotated centre or hit geometry for \(name): \(centre) \(tip) \(layout)")
      }
    }
    checkRotation("thumb", 1)
    checkRotation("slider", -1)
    let pick = midpoint(host.views[find("pick")!]!)
    let x = floor(pick.x)
    let yPick = floor(pick.y)
    // A background window does not forward ordinary clicks to its first responder.
    // Use the hit view for an ordinary click and the window for pointer capture.
    let location = point(x, yPick)
    guard let hit = host.contentHit(at: location), hit === host.views[find("pick")!] else {
      fatalError("missing pick control at \(location)")
    }
    func edge(_ type: NSEvent.EventType, flags: NSEvent.ModifierFlags = [], at p: NSPoint? = nil)
      -> NSEvent
    {
      NSEvent.mouseEvent(
        with: type, location: p ?? location, modifierFlags: flags,
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, eventNumber: 3, clickCount: 2, pressure: type == .leftMouseUp ? 0 : 0.5)!
    }
    var opened: [String] = []
    host.externalLinks.open = { url in
      opened.append(url.absoluteString)
      return true
    }
    host.mouseMoved(with: edge(.mouseMoved, at: overLink))
    guard NSCursor.current == .pointingHand else { fatalError("mouse move missed inline link") }
    link.mouseDown(with: edge(.leftMouseDown, at: overLink))
    link.mouseUp(with: edge(.leftMouseUp, at: besideLink))
    guard opened.isEmpty else { fatalError("released outside the link") }
    link.mouseDown(with: edge(.leftMouseDown, at: overLink))
    link.mouseUp(with: edge(.leftMouseUp, at: overLink))
    guard opened == ["https://example.test/details"] else {
      fatalError("inline link opened \(opened)")
    }
    let paragraph = host.views[find("paragraph")!]!
    func labels() -> [String]? {
      paragraph.accessibilityChildrenInNavigationOrder()?.compactMap {
        ($0 as? NSAccessibilityProtocol)?.accessibilityLabel()
      }.filter { !$0.isEmpty }
    }
    guard labels() == ["More details", "available"],
      link.accessibilityFrame().contains(window.convertPoint(toScreen: overLink)),
      !link.accessibilityFrame().contains(window.convertPoint(toScreen: besideLink)),
      link.accessibilityPerformPress(),
      opened == Array(repeating: "https://example.test/details", count: 2)
    else {
      fatalError(
        "inline link accessibility: \(String(describing: labels())), \(link.accessibilityFrame()), \(opened)"
      )
    }
    let beforeLink = host.views[find("link")!]!
    let hidden = host.views[find("hiddenLink")!]!
    guard window.makeFirstResponder(beforeLink) else { fatalError("focus the standalone link") }
    func key(_ code: UInt16, _ characters: String, shift: Bool = false) -> NSEvent {
      NSEvent.keyEvent(
        with: .keyDown, location: .zero, modifierFlags: shift ? [.shift] : [], timestamp: 0,
        windowNumber: window.windowNumber, context: nil, characters: characters,
        charactersIgnoringModifiers: characters, isARepeat: false, keyCode: code)!
    }
    beforeLink.keyDown(with: key(48, "\t"))
    guard window.firstResponder === link,
      link.convert(link.focusRingMaskBounds, to: nil).contains(overLink),
      !link.convert(link.focusRingMaskBounds, to: nil).contains(besideLink),
      hidden.focusRingMaskBounds.isEmpty, hidden.nextKeyView == nil
    else { fatalError("Tab should put the ring on the inline link") }
    func ring(_ link: NSView, in paragraph: NSView, x: Int, y: Int) -> Bool {
      let mask = macDrawBitmap(paragraph.bounds.size, 1) { context in
        let origin = link.convert(NSPoint.zero, to: paragraph)
        context.translateBy(x: origin.x, y: origin.y)
        link.drawFocusRingMask()
      }!
      // The mask was drawn from the bottom up.
      let row = Int(paragraph.bounds.height.rounded(.up)) - 1 - y
      return NSBitmapImageRep(cgImage: mask).colorAt(x: x, y: row)!.alphaComponent > 0
    }
    guard ring(link, in: paragraph, x: 8, y: 8), !ring(link, in: paragraph, x: 95, y: 8)
    else { fatalError("the ring covers the words beside its link") }
    // "Messages" stands above "Today", which ends first.
    let wrapped = host.views[find("wrapped")!]!
    let long = wrapped.subviews.first { $0 is SceneLinkTextView }!
    guard long.convert(long.focusRingMaskBounds, to: wrapped).contains(NSPoint(x: 50, y: 24)),
      ring(long, in: wrapped, x: 50, y: 8), ring(long, in: wrapped, x: 8, y: 24),
      !ring(long, in: wrapped, x: 50, y: 24)
    else { fatalError("the ring of a wrapped link should follow both of its lines") }
    let rebuilds = host.keyLoopRebuildCount
    link.keyDown(with: key(36, "\r"))
    link.keyDown(with: key(48, "\t", shift: true))
    guard opened == Array(repeating: "https://example.test/details", count: 3),
      window.firstResponder === beforeLink, host.keyLoopRebuildCount == rebuilds
    else { fatalError("Return and reverse Tab on an inline link") }
    let port = host.views[find("linkPort")!]! as! NSScrollView
    let lastLine = host.views[find("lastLine")!]!
    let clip = port.contentView
    func inView() -> Bool {
      clip.bounds.intersects(lastLine.convert(lastLine.focusRingMaskBounds, to: clip))
    }
    precondition(!inView())
    window.selectKeyView(following: lastLine.previousKeyView!)
    guard window.firstResponder === lastLine, inView() else { fatalError("reveal the last line") }
    hit.mouseDown(with: edge(.leftMouseDown))
    hit.mouseUp(with: edge(.leftMouseUp, flags: [.command, .shift, .option]))
    until("modified press at release") {
      text("detail") == "pickSAM/\(Int(x))/\(Int(yPick))/2"
    }
    host.rebuildKeyViewLoopIfNeeded()
    guard !hidden.focusRingMaskBounds.isEmpty, hidden.nextKeyView != nil else {
      fatalError("a shorter line must uncover the second link in the Tab order")
    }
    precondition(host.performAccessiblePress(find("pick")!))
    until("accessibility clears the mouse record") { text("detail") == "pick/0/0/0" }

    let chart = host.views[find("chart")!]!
    chart.setBoundsOrigin(NSPoint(x: 7, y: 11))
    let centre = midpoint(chart)
    let sample = point(centre.x + 50 * cos(.pi / 6), centre.y + 25)
    precondition(host.contentHit(at: sample) === chart)
    chart.mouseDown(with: edge(.leftMouseDown, at: sample))
    chart.mouseUp(with: edge(.leftMouseUp, at: sample))
    until("local press inside the border") { !text("local").isEmpty }
    let chartPoint = text("local")
    precondition(host.performAccessiblePress(find("chart")!))
    until("accessible press has no position") { text("local") == "0,0,0" }

    let chapter = host.views[find("chapter")!]!
    let chapterFrame = window.convertFromScreen(chapter.accessibilityFrame())
    let inside = NSPoint(x: chapterFrame.minX + 12, y: chapterFrame.maxY - 6)
    precondition(host.contentHit(at: inside) === chapter)
    chapter.mouseDown(with: edge(.leftMouseDown, at: inside))
    chapter.mouseUp(with: edge(.leftMouseUp, at: inside))
    until("press relative to the inline link") { text("local") != "0,0,0" }
    guard chartPoint == "134,44,2", text("local") == "12,6,2" else {
      fatalError("chart \(chartPoint), inline link \(text("local"))")
    }

    let origin = midpoint(thumb)
    let t = floor(ProcessInfo.processInfo.systemUptime)
    send(.leftMouseDown, origin.x, y: origin.y, at: t)
    send(.leftMouseDragged, origin.x + 2, y: origin.y, at: t + 0.03125)
    send(.leftMouseDragged, origin.x + 12, y: origin.y + 4, at: t + 0.0625)
    until("the first move narrows the band without ending the pan") {
      text("pan-state") == "12/4/M/" && midpoint(thumb).x == origin.x + 12
        && thumb.pointerTarget.touch >> 8 != 0
    }
    send(.leftMouseDragged, origin.x + 15, y: origin.y + 6, at: t + 0.09375)
    send(.leftMouseDragged, origin.x + 20, y: origin.y + 8, at: t + 0.125)
    send(.leftMouseUp, origin.x + 20, y: origin.y + 8, at: t + 0.140625)
    until("window deltas and last sample speed") { text("pan-state") == "20/8/MMR/160/64" }

    checkRotation("thumb", 1)
    let slider = host.views[find("slider")!]!
    let s = midpoint(slider)
    send(.leftMouseDown, s.x, y: s.y)
    send(.leftMouseDragged, s.x, y: s.y + 9)
    send(.leftMouseDragged, s.x + 15, y: s.y)
    send(.leftMouseUp, s.x + 15, y: s.y)
    send(.leftMouseDown, s.x, y: s.y)
    send(.leftMouseUp, s.x + 2, y: s.y)
    until("reserved axis then click") { text("pan-state") == "20/8/MMRC/160/64" }

    send(.leftMouseDown, s.x, y: s.y, at: t)
    send(.leftMouseDragged, s.x + 10, y: s.y - 5, at: t + 0.0625)
    send(.leftMouseUp, s.x + 12, y: s.y - 6, at: t + 0.125)
    until("last delta before release without a click") {
      text("pan-state") == "32/2/MMRCMMR/32/-16"
    }
    let next = midpoint(slider)
    send(.leftMouseDown, next.x, y: next.y, at: t)
    send(.leftMouseDragged, next.x - 8, y: next.y, at: t + 0.0625)
    window.resignKey()
    send(.leftMouseUp, next.x - 14, y: next.y, at: t + 0.125)
    until("interruption calls cancel once") { text("pan-state") == "24/2/MMRCMMRMK/0/0" }
    window.becomeKey()

    let card = host.views[find("card")!]! as! SceneBoxView
    let mode = host.views[find("mode")!]!
    // The point is 42 local points from the right and 31.5 after scaling.
    let start = card.convert(NSPoint(x: card.bounds.maxX - 42, y: 10), to: host)
    precondition(host.contentHit(at: point(start.x, start.y)) === card)
    func grade(_ type: NSEvent.EventType, _ offset: CGFloat = 0) {
      send(type, start.x + offset, y: start.y)
    }
    func toggle(_ expected: String) {
      precondition(host.performAccessiblePress(find("mode")!))
      until(expected) { text("log") == expected }
    }
    grade(.leftMouseDown)
    grade(.leftMouseDragged, 12)
    until("cancel before lift") { text("log") == "MK" && !card.pointerTarget.listens }
    toggle("MKB")
    grade(.leftMouseDragged, 24)
    grade(.leftMouseUp, 24)
    grade(.leftMouseDown)
    toggle("MKBB")
    toggle("MKBBB")
    grade(.leftMouseDragged, 20)
    grade(.leftMouseUp, 20)
    grade(.leftMouseDown)
    grade(.leftMouseDragged, 12)
    until("only a new drag can grade") { text("log") == "MKBBBMK" }
    grade(.leftMouseUp, 12)
    grade(.leftMouseDown)
    grade(.leftMouseDragged, 12)
    grade(.leftMouseUp, 12)
    until("outer pan takes the drag") { text("log") == "MKBBBMKO" }
    precondition(host.views[find("mode")!] === mode)
    let buttonPoint = mode.convert(NSPoint(x: 12, y: 10), to: nil)
    let buttonDown = edge(.leftMouseDown, at: buttonPoint)
    precondition(
      host.contentHit(at: buttonPoint) === mode && !host.pointerInput.route(host, buttonDown))
    mode.mouseDown(with: buttonDown)
    mode.mouseUp(with: edge(.leftMouseUp, at: buttonPoint))
    until("button inside disabled pan") { text("log") == "MKBBBMKOB" }

    let empty = host.views[find("empty")!]! as! SceneBoxView
    let p = midpoint(empty)
    toggle("MKBBBMKOBB")
    until("empty box disabled") { empty.pointerTarget.touch & 4 == 0 }
    toggle("MKBBBMKOBBB")
    until("empty box enabled") { empty.pointerTarget.touch & 4 != 0 }
    send(.leftMouseDown, p.x, y: p.y)
    send(.leftMouseDragged, p.x + 12, y: p.y)
    until("empty box cancelled") { text("log") == "MKBBBMKOBBBMK" }
    send(.leftMouseDragged, p.x + 24, y: p.y)
    send(.leftMouseUp, p.x + 24, y: p.y)
    until("pointer survives cancellation") {
      text("pointer") == "MMU" && text("log") == "MKBBBMKOBBBMK"
    }

    toggle("MKBBBMKOBBBMKB")
    let outside = card.convert(NSPoint(x: card.bounds.maxX - 52, y: 10), to: host)
    precondition(host.contentHit(at: point(outside.x, outside.y)) === card)
    send(.leftMouseDown, outside.x, y: outside.y)
    send(.leftMouseDragged, outside.x + 12, y: outside.y)
    send(.leftMouseUp, outside.x + 12, y: outside.y)
    until("outside the card band the parent pans") { text("log") == "MKBBBMKOBBBMKBO" }

    host.updatePointerTarget(windowPoint: point(283))
    guard host.currentCursor == .resizeLeftRight else { fatalError("missing divider cursor") }
    until("divider hover") { text("hover") == "in/0" }
    let motion = NSEvent.mouseEvent(
      with: .mouseMoved, location: point(283), modifierFlags: [],
      timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
      context: nil, eventNumber: 2, clickCount: 0, pressure: 0)!
    NSCursor.crosshair.push()
    window.resignKey()
    host.mouseMoved(with: motion)
    host.cursorUpdate(with: motion)
    precondition(host.hoveredNode == nil && NSCursor.current == .crosshair)
    host.mouseExited(with: motion)
    guard host.hoveredNode == nil, host.currentCursor == .arrow, NSCursor.current == .crosshair
    else { fatalError("inactive window kept hover or set another window's cursor") }
    NSCursor.pop()
    until("divider exit on window change") { text("hover") == "out/1" }
    window.becomeKey()
    host.mouseMoved(with: motion)
    until("reenter after activation") { text("hover") == "in/1" }
    send(.leftMouseDown, 283)
    until("down") { text("sample") == "mouse/0/1/3" }
    send(.leftMouseDragged, 403, .shift)
    until("pane at 400") {
      strip.convert(.zero as NSPoint, to: host).x == 400 && text("sample") == "123/25/shift"
    }
    send(.leftMouseDragged, 390)
    send(.leftMouseDragged, 353)
    // The divider widens on pointerup. Sample the cursor during that publication,
    // before another mouse event can refresh it.
    let inbox = host.views[find("inbox")!]!
    precondition(host.pointerInput.cursor(inbox) == .resizeLeftRight)
    strip.postsFrameChangedNotifications = true
    var released = false
    let observer = NotificationCenter.default.addObserver(
      forName: NSView.frameDidChangeNotification, object: strip, queue: nil
    ) { _ in
      MainActor.assumeIsolated {
        if strip.frame.width == 8 { released = host.pointerInput.cursor(inbox) == .crosshair }
      }
    }
    send(.leftMouseUp, 60)
    until("last move before up") {
      strip.convert(.zero as NSPoint, to: host).x == 350 && text("counts") == "1/2/1"
    }
    NotificationCenter.default.removeObserver(observer)
    guard released else { fatalError("released divider retained its cursor") }
    send(.leftMouseDown, 353)
    window.resignKey()
    send(.leftMouseUp, 482)
    until("one release on cancellation") { text("counts") == "2/2/2" }
    window.becomeKey()
    guard let button = host.views[find("drag")!] else { fatalError("missing drag button") }
    let center = midpoint(button)
    send(.leftMouseDown, center.x, y: center.y)
    precondition(host.hoveredNode == find("drag"), "a down without motion missed hover")
    send(.leftMouseUp, center.x, [.shift], y: center.y)
    until("press after up") {
      text("edges") == "DHU/1" && text("detail").hasPrefix("dragS/")
        && text("detail").hasSuffix("/1")
    }
    send(.leftMouseDown, center.x, y: center.y, at: t)
    send(.leftMouseDragged, center.x + 15, y: center.y, at: t + 0.0625)
    send(.leftMouseUp, center.x + 15, y: center.y, at: t + 0.25)
    until("pointer drag and pan with a pause before release") {
      text("edges") == "DHUDMU/1" && text("pan-state") == "39/2/MMRCMMRMKMR/0/0"
    }
    send(.leftMouseDown, center.x, y: center.y)
    send(.leftMouseDragged, center.x + 7, y: center.y)
    until("pan before replacement") {
      text("edges") == "DHUDMUDM/1" && text("pan-state") == "46/2/MMRCMMRMKMRM/0/0"
    }
    guard window.makeFirstResponder(lastLine) else { fatalError("focus the last line") }
    let narrow = lastLine.focusRingMaskBounds
    ringUpdates = []
    _ = host.performAccessiblePress(find("replace")!)
    until("replacement") { find("other") != nil }
    let wide = lastLine.focusRingMaskBounds
    guard wide.minX > narrow.minX, let update = ringUpdates.last, update.link === lastLine,
      update.mask == wide
    else { fatalError("the ring stays where its link was: \(narrow) \(wide) \(ringUpdates)") }
    send(.leftMouseUp, center.x, y: center.y)
    _ = host.performAccessiblePress(find("other")!)
    until("only the explicit press and no stale release") {
      text("edges") == "DHUDMUDM/2" && text("pan-state") == "46/2/MMRCMMRMKMRM/0/0"
    }
    checkCursor("box", 8, .openHand)
    precondition(host.pointerInput.cursor(inbox) == nil, "auto kept the old cursor")
    let prefix = checkCursor("paragraph", 8, .arrow)
    let moved = checkCursor("paragraph", 48, .pointingHand)
    let frame = link.accessibilityFrame()
    guard labels() == ["Read", "More details", "available"],
      !frame.contains(window.convertPoint(toScreen: prefix)),
      frame.contains(window.convertPoint(toScreen: moved))
    else { fatalError("stale inline link frame or reading order") }
    let updated = titles("paragraph")
    guard updated[8].isEmpty, updated[48] == "Read them" else {
      fatalError("stale inline tooltip \(updated)")
    }
    // Other words before a link move it in a paragraph that keeps its size.
    let further = titles("shifted")
    guard more.count == further.count, let end = more.lastIndex(of: "More"),
      let start = further.firstIndex(of: "More"), let last = further.lastIndex(of: "More"),
      last > end + 10, abs((last - start) - (end - more.firstIndex(of: "More")!)) < 2
    else { fatalError("stale tooltip area \(more) \(further)") }
    // The same words without their link keep no area.
    _ = titles("unlinked")
    let unlinked = host.views[find("unlinked")!]! as! SceneTextView
    guard unlinked.label?.text == "Old words", !toolTips.contains(where: { $0.view === unlinked })
    else { fatalError("a tooltip area outlived its link") }
    // One link gains a title, one gets other words before it, and one is no longer inert.
    let both = [titles("wrapped"), titles("wrapped", y: 24)]
    let pushed = titles("cut").firstIndex(of: "A long message")
    guard both.allSatisfy({ $0[8] == "This day" }), pushed! > letters.first! + 10,
      titles("held")[8] == "Not yet"
    else { fatalError("stale tooltip \(both) \(pushed ?? -1) \(titles("held"))") }

    let inboxPoint = midpoint(inbox)
    send(.leftMouseDown, inboxPoint.x, y: inboxPoint.y)
    window.resignKey()
    window.becomeKey()
    send(.leftMouseUp, inboxPoint.x, y: inboxPoint.y)
    until("cancel without release or press") { text("edges") == "DHUDMUDMBK/2" }

    // The toolbar can take the hit between mouse down and mouse up.
    window.styleMask.insert(.fullSizeContentView)
    window.layoutIfNeeded()
    let y = host.safeAreaInsets.top + 4
    let divider = point(353, y)
    host.updatePointerTarget(windowPoint: divider)
    guard host.currentCursor == .resizeLeftRight else { fatalError("missing exposed cursor") }
    send(.leftMouseDown, 70, y: y)
    until("capture before toolbar") { text("edges") == "DHUDMUDMBKB/2" }
    window.toolbar = NSToolbar(identifier: "navigation")
    window.layoutIfNeeded()
    guard !window.contentLayoutRect.contains(divider),
      host.hitTest(host.superview!.convert(divider, from: nil)) === strip
    else { fatalError("toolbar did not cover the divider") }
    send(.leftMouseUp, 70, y: y)
    until("release under toolbar") { text("edges").hasPrefix("DHUDMUDMBKBE") }
    _ = host.performAccessiblePress(find("other")!)
    until("press after toolbar") { text("edges").hasSuffix("/3") }
    NSCursor.crosshair.push()
    defer { NSCursor.pop() }
    host.updatePointerTarget(windowPoint: divider)
    let cursor = host.currentCursor == .resizeLeftRight || NSCursor.current != .crosshair
    let down = NSEvent.mouseEvent(
      with: .leftMouseDown, location: divider, modifierFlags: [],
      timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
      context: nil, eventNumber: 1, clickCount: 1, pressure: 0.5)!
    let captured = host.pointerInput.route(host, down)
    guard !cursor, !captured, text("edges") == "DHUDMUDMBKBE/3" else {
      fatalError(
        "toolbar hit reached content, cursor=\(cursor) capture=\(captured) \(text("edges"))")
    }
  }
}
