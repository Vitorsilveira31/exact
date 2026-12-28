/// Moves the focus through toolbars and grids with Tab and the arrow keys.
extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    // A release build drops the message of a failed precondition.
    var failures: [String] = []
    func settle(_ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(5)
      while !ready(), Date() < limit {
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func focused() -> String {
      host.activeFocusedMacNodeId().flatMap { host.testIds[$0] } ?? "nothing"
    }
    func check(_ name: String, _ step: String, line: UInt = #line) {
      if focused() != name {
        failures.append("line \(line): \(step) focuses \(focused()), not \(name)")
      }
    }
    func said(_ words: String, _ label: String = "said", line: UInt = #line) {
      settle { text(label) == words }
      if text(label) != words {
        failures.append("line \(line): \(label) \(text(label)), not \(words)")
      }
    }
    func focus(_ name: String, line: UInt = #line) {
      if !host.focusMacNodeById(find(name)!, notifyEngine: true) {
        failures.append("line \(line): \(name) refuses the focus")
      }
    }
    var front: NSWindow = window
    func key(_ characters: String, _ code: UInt16, _ flags: NSEvent.ModifierFlags = []) {
      front.sendEvent(
        NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: flags,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: front.windowNumber,
          context: nil, characters: characters, charactersIgnoringModifiers: characters,
          isARepeat: false, keyCode: code)!)
      // A worker answers a key before the window takes the next one.
      settle { !host.shortcutInput.hasPendingKey }
    }
    let special: [String: (NSEvent.SpecialKey, UInt16)] = [
      "left": (.leftArrow, 123), "right": (.rightArrow, 124), "down": (.downArrow, 125),
      "up": (.upArrow, 126), "home": (.home, 115), "end": (.end, 119),
    ]
    /// Presses keys one after another and names the control that each one focuses.
    func walk(_ steps: [(String, String)], line: UInt = #line) {
      for (name, target) in steps {
        let control = name.hasPrefix("^")
        let (pressed, code) = special[control ? String(name.dropFirst()) : name]!
        // An arrow key of a Mac keyboard says that it is one.
        key(
          String(pressed.unicodeScalar), code,
          control ? [.control, .function] : [.function, .numericPad])
        check(target, name, line: line)
      }
    }
    func tab(_ target: String, back: Bool = false, line: UInt = #line) {
      key(back ? "\u{19}" : "\t", 48, back ? .shift : [])
      check(target, back ? "Shift-Tab" : "Tab", line: line)
    }

    settle { find("after").flatMap { host.views[$0] } != nil }
    // No event loop has run. If a key is the first to ask for events, AppKit can lock up.
    _ = NSApp.nextEvent(matching: .any, until: nil, inMode: .default, dequeue: false)
    window.layoutIfNeeded()
    window.becomeKey()
    // A background run draws a dialog inside the page. Use a real sheet.
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs

    // Each group is one stop. A field in a toolbar and a group with its own keys stay as they were.
    focus("before")
    for name in ["bold", "search", "top", "one", "day-4", "open-1", "first", "second", "after"] {
      tab(name)
    }
    for name in ["second", "first", "open-1", "day-4", "one", "top", "search", "bold", "before"] {
      tab(name, back: true)
    }

    tab("bold")
    walk([("right", "italic"), ("right", "code"), ("right", "check"), ("right", "lock")])
    walk([
      ("right", "help"), ("right", "bold"), ("left", "help"), ("home", "bold"), ("end", "help"),
    ])
    walk([("left", "lock"), ("up", "lock"), ("down", "lock"), ("^home", "lock")])
    said("Home", "heard")
    tab("top")
    tab("lock", back: true)
    // The field keeps its arrows and stands before the control that had the focus last.
    tab("search", back: true)
    walk([("left", "search"), ("right", "search")])
    tab("lock")

    focus("top")
    walk([("down", "low"), ("down", "top"), ("up", "low"), ("left", "low"), ("home", "top")])
    // A group picks its own stop, whatever `tabindex` its members have.
    walk([("end", "low")])
    tab("one")
    tab("low", back: true)
    tab("one")
    walk([("left", "two"), ("left", "one"), ("right", "two"), ("home", "one"), ("end", "two")])

    // A grid keeps the column, passes a gap and stops at its edges.
    tab("day-4")
    walk([("left", "day-4"), ("right", "day-6"), ("right", "day-6"), ("up", "day-3")])
    walk([("left", "day-2"), ("down", "day-8"), ("up", "day-2"), ("up", "day-2"), ("end", "day-3")])
    walk([("^end", "day-9"), ("home", "day-7"), ("^home", "day-1"), ("down", "day-4")])
    said("ArrowDown", "heard")
    tab("open-1")
    tab("day-4", back: true)
    walk([("right", "day-6")])
    tab("open-1")
    tab("day-4", back: true)
    focus("day-4")
    walk([("right", "day-6")])
    key(" ", 49)
    settle {
      host.snapshot.map { ($0.row(find("day-6")!, .authored) as ExactSceneAuthored?)?.state ?? 0 }
        != 0
    }
    tab("open-1")
    tab("day-6", back: true)
    tab("open-1")

    // Two controls of one cell. The nearest one takes the focus of a control that goes.
    walk([
      ("right", "cut-1"), ("down", "cut-2"), ("up", "cut-1"), ("left", "open-1"), ("end", "cut-1"),
    ])
    key(" ", 49)
    settle { find("cut-1") == nil }
    check("cut-2", "a removed row")
    key(" ", 49)
    settle { find("cut-2") == nil }
    check("cut-3", "a removed row")

    focus("lock")
    key(" ", 49)
    settle { host.snapshot?.node(find("lock")!).map { $0.flags & SceneFlag.disabled != 0 } == true }
    check("help", "a disabled control")
    focus("italic")
    key(" ", 49)
    settle { find("italic") == nil }
    check("code", "a removed control")
    walk([("left", "bold")])

    focus("first")
    walk([("right", "first")])
    said("own ArrowRight", "heard")

    focus("outer")
    walk([("right", "outside"), ("right", "outer")])
    focus("toggle")
    for hidden in [true, false] {
      key(" ", 49)
      settle { host.snapshot?.isAccessibilityHidden(find("extra")!) == hidden }
      walk([("right", hidden ? "last" : "extra"), ("home", "toggle")])
      tab("options")
      tab("toggle", back: true)
    }

    // A row that scrolls out of a virtualized grid hands on the focus, not the scroll position.
    focus("line-0")
    walk([("down", "line-1")])
    if let list = find("line-1").flatMap({ host.views[$0]?.enclosingScrollView }) {
      for step in 1...20 {
        list.contentView.scroll(to: NSPoint(x: 0, y: CGFloat(step) * 100))
        list.reflectScrolledClipView(list.contentView)
        let next = Date().addingTimeInterval(0.05)
        settle { Date() > next }
      }
      settle { find("line-1") == nil }
      let top = list.contentView.bounds.minY
      if top != 2000 || find("line-1") != nil { failures.append("the grid scrolls back to \(top)") }
      if !focused().hasPrefix("line-") { failures.append("a scroll focuses \(focused())") }
    } else {
      failures.append("the virtualized grid does not scroll")
    }

    // A dialog has a plain window, so the focused control hands on the key.
    if !host.performAccessiblePress(find("options")!) { failures.append("options refuses a press") }
    func sheet() -> NSWindow? { find("start").flatMap { host.views[$0]?.window } }
    settle { sheet()?.sheetParent === window }
    if let sheet = sheet(), sheet.sheetParent === window {
      front = sheet
      focus("start")
      walk([("right", "center"), ("end", "finish"), ("right", "start"), ("left", "finish")])
      tab("done")
      tab("finish", back: true)
    } else {
      failures.append("no sheet opens")
    }

    if !failures.isEmpty { fatalError(failures.joined(separator: "\n")) }
    print("group keys passed")
  }
}
