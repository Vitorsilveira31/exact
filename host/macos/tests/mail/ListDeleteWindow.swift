extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong engine")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(15)
      while !ready() {
        if Date() > deadline { fatalError("\(label): \(text("selected")) /\(text("log"))") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func check(_ ok: Bool, _ label: String) {
      guard !ok else { return }
      let responder = String(describing: window.firstResponder)
      fatalError("\(label): \(text("selected")) /\(text("log")), focus \(responder)")
    }
    func click(_ name: String, _ flags: NSEvent.ModifierFlags = []) {
      let row = host.views[find(name)!] as! SceneControlView
      let point = row.convert(NSPoint(x: row.bounds.midX, y: row.bounds.midY), to: nil)
      for type in [NSEvent.EventType.leftMouseDown, .leftMouseUp] {
        let event = NSEvent.mouseEvent(
          with: type, location: point, modifierFlags: flags,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: 0)!
        if type == .leftMouseDown { row.mouseDown(with: event) } else { row.mouseUp(with: event) }
      }
    }
    func key(_ special: NSEvent.SpecialKey, _ flags: NSEvent.ModifierFlags = [], held: Bool = false)
    {
      let characters = String(special.unicodeScalar)
      window.sendEvent(
        NSEvent.keyEvent(
          with: .keyDown, location: .zero, modifierFlags: flags,
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
          context: nil, characters: characters, charactersIgnoringModifiers: characters,
          isARepeat: held, keyCode: special == .delete ? 51 : 117)!)
    }
    let command = #selector(NSText.delete(_:))
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs
    func answer(_ button: Int) {
      until("the alert") {
        dialogs.openAlerts[find("confirm")!]?.alert?.window.sheetParent === window
      }
      dialogs.openAlerts[find("confirm")!]!.alert!.buttons[button].performClick(nil)
      until("no alert") { dialogs.openAlerts.isEmpty }
    }

    until("the rows") { find("A") != nil && find("row-A") != nil }
    _ = NSApp.nextEvent(matching: .any, until: nil, inMode: .default, dequeue: false)
    window.becomeKey()
    let edit = NSApp.mainMenu!.items.compactMap(\.submenu).first { $0.title == "Edit" }!
    check(
      edit.items.filter { $0.action == command && $0.title == "Delete" }.count == 1,
      "the menu has \(edit.items.map(\.title))")

    let list = (host.views[find("cards")!] as! SceneScrollView).flippedDoc
    click("A")
    until("click A") { text("selected") == "A" }
    click("C", .command)
    until("click C") { text("selected") == "A,C" }
    check(window.firstResponder === list && list.responds(to: command), "the list has the command")

    // The menu, and each key once for the whole selection.
    check(window.firstResponder!.tryToPerform(command, with: nil), "Edit > Delete has no target")
    until("Edit > Delete") { text("log") == " ask A+C" }
    answer(1)
    check(window.firstResponder === list, "the focus after Cancel")
    key(.deleteForward)
    until("Forward Delete") { text("log") == " ask A+C Delete ask A+C" }
    answer(1)
    // The app hears a key first and can keep it. A key that stays down asks once.
    key(.delete, .shift)
    key(.delete, held: true)
    until("two keys that delete nothing") { text("log").hasSuffix("ask A+C Backspace Backspace") }
    RunLoop.main.run(until: Date().addingTimeInterval(0.2))
    check(text("log").hasSuffix(" Backspace Backspace") && dialogs.openAlerts.isEmpty, "a repeat")

    // The field keeps the command while it has the insertion point.
    let search = macFocusTargetView(host.views[find("search")!]!)
    check(window.makeFirstResponder(search), "the search field")
    guard let editor = window.firstResponder as? NSTextView else { fatalError("no editor") }
    let heard = text("log")
    editor.setSelectedRange(NSRange(location: 0, length: 2))
    check(editor.tryToPerform(command, with: nil) && editor.string == "rds", "Delete in the field")
    key(.delete)
    key(.deleteForward)
    RunLoop.main.run(until: Date().addingTimeInterval(0.2))
    check(editor.string == "ds" && text("log") == heard, "the keys in the field: \(editor.string)")

    // After the deletion the list still has the focus, for a second Delete.
    check(window.makeFirstResponder(list), "the list")
    key(.delete)
    until("Delete") { text("log") == heard + " Backspace ask A+C" }
    answer(0)
    until("the next card") { text("selected") == "D" && find("A") == nil }
    check(window.firstResponder === list, "the focus after the deletion")
    key(.delete)
    until("a second Delete") { text("log").hasSuffix("remove Backspace ask D") }
    answer(1)

    // Without a selection the command has no target, and the page hears the key.
    guard host.performAccessiblePress(find("clear")!) else { fatalError("clear refused") }
    until("no selection") { text("selected").isEmpty && !list.responds(to: command) }
    key(.delete)
    until("a key without a selection") { text("log").hasSuffix("ask D Backspace") }

    // The swipe of a row deletes that row alone.
    guard host.performAccessiblePress(find("row-D-delete")!) else { fatalError("no swipe") }
    until("the swipe") { text("log").hasSuffix("ask D Backspace swipe D") }
  }
}
