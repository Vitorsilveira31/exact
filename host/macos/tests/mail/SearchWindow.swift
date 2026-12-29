extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }

    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String? { find(name).flatMap { host.snapshot?.text($0) } }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(4)
      while !ready() {
        if Date() > deadline {
          fatalError(
            "waiting for \(label), toolbar \(window.toolbar?.items.map(\.label) ?? []), echo \(text("echo") ?? "-"), events \(text("events") ?? "-")"
          )
        }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    func check(_ condition: Bool, line: Int = #line) {
      if !condition { fatalError("search window line \(line), events \(text("events") ?? "-")") }
    }
    func press(_ name: String) {
      guard let id = find(name), host.performAccessiblePress(id) else {
        fatalError("press \(name)")
      }
    }
    func search() -> NSSearchToolbarItem? {
      let fields = window.toolbar?.items.compactMap { $0 as? NSSearchToolbarItem } ?? []
      check(fields.count <= 1)
      return fields.first
    }
    func typing(_ field: NSTextField?) -> [Bool] {
      guard let editor = field?.currentEditor() as? NSTextView else { return [] }
      return [
        editor.isAutomaticQuoteSubstitutionEnabled, editor.isAutomaticDashSubstitutionEnabled,
        editor.isContinuousSpellCheckingEnabled,
      ]
    }
    func recents() -> [String] {
      search()?.searchField.searchMenuTemplate?.items.map(\.title) ?? []
    }
    func choose(_ title: String) {
      let rows = search()?.searchField.searchMenuTemplate?.items ?? []
      guard let item = rows.first(where: { $0.title == title }), let action = item.action,
        (item.target as? NSMenuItemValidation)?.validateMenuItem(item) == true
      else { fatalError("no live \(title) in \(recents())") }
      check(NSApp.sendAction(action, to: item.target, from: item))
    }
    window.setContentSize(NSSize(width: 390, height: 688))
    until("search toolbar") { search()?.searchField.window === window && find("search") != nil }
    // On the direct owner, a blur can replace the next editor inside the focus request.
    if !macCoreOffMain {
      guard let prior = find("prior"), let target = find("search") else {
        fatalError("missing fields")
      }
      check(host.focusMacNodeById(prior, notifyEngine: true))
      check(window.makeFirstResponder(host))
      check(host.fieldFocus?.node == prior && host.fieldFocus?.ending == true)
      check(!host.focusMacNodeById(target, notifyEngine: true))
      until("blur moved search inline") { search() == nil && host.views[target] is NSTextField }
      check(host.fieldFocus == nil && text("events") == "")
      press("move")
      until("mount compact toolbar") { search()?.searchField.window === window }
    }
    guard let item = search(), let id = find("search") else { fatalError("search disappeared") }
    check((window.toolbarStyle == .unifiedCompact) == expectsWorker)
    let field = item.searchField
    check(field.placeholderString == "Find mail" && field.isEnabled)
    check(!window.toolbar!.items.contains { $0.label == "Action" })
    check(host.views[id]?.isHiddenOrHasHiddenAncestor != false)
    press("grade")
    until("grade completed") { text("advanced") == "!" }
    check(
      host.views[find("card")!]?.layer?.animation(forKey: "exact.transform.translation.x") == nil)
    until("focus after grade") { field.currentEditor() != nil && text("events") == "F" }
    check(host.focusMacNodeById(id, notifyEngine: false))
    check(host.focusMacNodeById(id, notifyEngine: true))
    check(host.focusMacNodeById(id, notifyEngine: true))
    until("compact search") { field.currentEditor() != nil && text("events") == "F" }
    check(window.makeFirstResponder(host))
    until("compact blur") { text("events") == "FB" }
    window.setContentSize(NSSize(width: 990, height: 688))
    press("open")
    until("visible split") { find("page") != nil && search()?.searchField === field }
    check(host.focusMacNodeById(id, notifyEngine: true))
    until("native focus") { text("events") == "FBF" && field.currentEditor() != nil }
    guard let editor = field.currentEditor() as? NSTextView else { fatalError("missing editor") }
    check(typing(field) == [true, false, false])
    press("relax")
    until("typing follows the app") { typing(field) == [true, true, true] }
    // A person's own choice in the Edit menu survives an update that changes something else.
    editor.isAutomaticQuoteSubstitutionEnabled = false
    press("relax")
    until("strict typing") { typing(field) == [false, false, false] }
    func scope() -> NSButton? {
      window.toolbar?.items.first { $0.label == "All decks" }?.view as? NSButton
    }
    editor.setMarkedText(
      "かな", selectedRange: NSRange(location: 2, length: 0),
      replacementRange: NSRange(location: 0, length: 0))
    let candidate = editor.markedRange()
    let action = window.toolbar!.items.first { $0.label == "All decks" }
    check(action?.image != nil || scope()?.image != nil)
    check(candidate.length == 2 && scope()?.state == .off)
    scope()?.performClick(nil)
    // AppKit can toggle the button before the worker publishes the marked query.
    until("search all decks") { scope()?.state == .on && text("searches") == "oneかな" }
    check(field.currentEditor() === editor && editor.markedRange() == candidate)
    check(text("events") == "FBF")
    editor.insertText("仮名", replacementRange: candidate)
    until("apply converted query once") { text("searches") == "oneかなall仮名" }
    // Edits in one turn of the run loop, or directly after each other, are one undo step.
    RunLoop.main.run(until: Date().addingTimeInterval(0.01))
    editor.breakUndoCoalescing()
    editor.insertText("fuji", replacementRange: NSRange(location: 0, length: 2))
    until("results") { text("echo") == "Query: fuji" }
    editor.undoManager!.undo()
    until("undo in the toolbar") { text("echo") == "Query: 仮名" && field.stringValue == "仮名" }
    editor.undoManager!.redo()
    until("redo in the toolbar") { text("echo") == "Query: fuji" }
    RunLoop.main.run(until: Date().addingTimeInterval(0.01))
    editor.breakUndoCoalescing()
    editor.insertText("mount fuji", replacementRange: NSRange(location: 0, length: 4))
    until("limit in the toolbar") { text("echo") == "Query: mount fu" }
    check(field.stringValue == "mount fu")
    editor.undoManager!.undo()
    until("undo at the limit") { text("echo") == "Query: fuji" && field.stringValue == "fuji" }
    // The field hears the plain paste shortcut, and the app's own item keeps it.
    let own = NSMenuItem(
      title: "Own", action: #selector(NSText.selectAll(_:)), keyEquivalent: "V")
    own.target = editor
    NSApp.mainMenu!.items[0].submenu!.addItem(own)
    editor.setSelectedRange(NSRange(location: 4, length: 0))
    let chord = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: [.command, .shift], timestamp: 0,
      windowNumber: window.windowNumber, context: nil, characters: "V",
      charactersIgnoringModifiers: "V", isARepeat: false, keyCode: 9)!
    check(field.performKeyEquivalent(with: chord))
    check(editor.selectedRange() == NSRange(location: 0, length: 4) && field.stringValue == "fuji")
    own.menu!.removeItem(own)
    let original = host.additionalSafeAreaInsets
    func checkSplit(_ width: Int, _ left: Int, _ right: Int) {
      guard let page = find("page"), let pane = host.views[page],
        let inner = find("safe-detail").flatMap({ host.views[$0] }),
        let action = find("swap").flatMap({ host.views[$0] }) as? SceneControlView
      else { fatalError("missing detail controls") }
      func frame(_ view: NSView) -> NSRect { view.convert(view.bounds, to: host) }
      var extra = original
      extra.left += CGFloat(left)
      extra.right += CGFloat(right)
      host.additionalSafeAreaInsets = extra
      let origin: CGFloat = width == 390 ? 0 : 320
      let deadline = Date().addingTimeInterval(3)
      until("displayed split at \(width) with \(extra)") {
        if Date() > deadline {
          fatalError(
            "split at \(width), host \(host.safeAreaRect), scene \(String(describing: host.snapshot?.node(page)?.x)), pane \(frame(pane)), inner \(frame(inner)), action \(frame(action))"
          )
        }
        guard host.bounds.width == CGFloat(width), host.safeAreaInsets.left == extra.left,
          host.safeAreaInsets.right == extra.right, host.snapshot?.node(page)?.x == Float(origin)
        else { return false }
        let safe = frame(pane).intersection(host.safeAreaRect)
        return frame(pane).minX == origin && frame(pane).maxX == CGFloat(width)
          && frame(inner).minX == safe.minX && frame(inner).maxX == safe.maxX
          && frame(action).maxX == safe.maxX - 16
      }
      check(!window.styleMask.contains(.fullSizeContentView))
      let center = NSPoint(x: frame(action).midX, y: frame(action).midY)
      check(host.contentHit(at: host.convert(center, to: nil)) === action)
      check(action.isAccessibilityElement() && action.accessibilityLabel() == "Swap")
    }
    editor.setSelectedRange(NSRange(location: 1, length: 2))
    press("neighbor")
    until("neighbor") { window.toolbar?.items.contains { $0.label == "Hide" } == true }
    let buttons = window.toolbar!.items
    check(buttons.first { $0.label == "Folders" }?.isNavigational == true)
    check(buttons.first { $0.label == "Hide" }?.isNavigational == false)
    check(search() === item && field.currentEditor() === editor)
    check(editor.selectedRange() == NSRange(location: 1, length: 2))
    check(host.activeFocusedMacNodeId() == id)
    editor.setMarkedText(
      "海", selectedRange: NSRange(location: 1, length: 0),
      replacementRange: editor.selectedRange())
    func publish(_ name: String) {
      // A user press ends composition. Publish a change from the app while the editor owns marked text.
      guard let session = host.session, let scene = host.snapshot, let neighbor = find(name),
        let button = scene.node(neighbor)
      else { fatalError("missing command") }
      let target = ExactSceneTarget(
        revision: scene.header.revision, node: neighbor, generation: button.generation)
      check(postAppPress(session, target, scene))
      host.take()
    }
    until("marked query") { text("echo") == "Query: f海i" }
    let marked = editor.markedRange()
    for right in [68, 0] {
      checkSplit(990, 0, right)
      check(search() === item && field.currentEditor() === editor)
      check(editor.hasMarkedText() && editor.markedRange() == marked && editor.string == "f海i")
      check(text("echo") == "Query: f海i" && text("events") == "FBF")
    }
    publish("neighbor")
    until("remove neighbor") { window.toolbar?.items.contains { $0.label == "Hide" } == false }
    check(search() === item && field.currentEditor() === editor)
    check(editor.hasMarkedText() && text("echo") == "Query: f海i")
    func holdWrite() {
      publish("hold")
      until("held write") { (field as? MacHeaderSearch)?.pendingValue == "server" }
    }
    holdWrite()
    editor.insertText("uj", replacementRange: editor.markedRange())
    check(!editor.hasMarkedText() && editor.string == "fuji")
    editor.doCommand(by: #selector(NSResponder.insertNewline(_:)))
    until("submit") { text("events") == "FBFS" }
    // The scope switch above confirmed one conversion of its own.
    check(text("completions") == "仮名|仮名fuji|uj" && editor.string == "fuji")
    // Only the submitted query is recent. Neither 仮名 nor the marked text was submitted.
    until("one recent search") { recents() == ["fuji", "", "Clear Recent Searches"] }
    editor.insertText("ume", replacementRange: NSRange(location: 0, length: 4))
    until("another query") { text("echo") == "Query: ume" }
    let before = text("searches") ?? ""
    choose("fuji")
    until("search again once") {
      text("searches") == before + "againfuji" && editor.string == "fuji"
    }
    check(field.currentEditor() === editor && field.recentsAutosaveName == nil)
    editor.selectAll(nil)
    editor.setMarkedText(
      "fuji", selectedRange: NSRange(location: 4, length: 0),
      replacementRange: editor.selectedRange())
    holdWrite()
    editor.unmarkText()
    until("release without a new frame") { editor.string == "server" }
    editor.insertText("fuji", replacementRange: NSRange(location: 0, length: 6))
    until("restored query") { text("echo") == "Query: fuji" }
    check(window.makeFirstResponder(host))
    until("blur") { text("events") == "FBFSB" }
    check(host.focusMacNodeById(id, notifyEngine: true))
    until("refocus") { text("events") == "FBFSBF" }
    press("block")
    until("blocked header") { search()?.searchField.isEnabled == false }
    check(!host.focusMacNodeById(id, notifyEngine: true))
    until("retire blocked focus") { host.fieldFocus == nil && field.currentEditor() == nil }
    press("block")
    until("unblocked header") { search()?.searchField.isEnabled == true }
    check(host.focusMacNodeById(id, notifyEngine: true))
    until("new visit") { text("events") == "FBFSBFF" }
    func markSearch() {
      guard let editor = search()?.searchField.currentEditor() as? NSTextView else {
        fatalError("no editor to mark")
      }
      editor.setMarkedText(
        "海", selectedRange: NSRange(location: 1, length: 0),
        replacementRange: NSRange(location: 1, length: editor.string.utf16.count - 2))
      check(editor.hasMarkedText())
    }
    markSearch()
    publish("move")
    until("inline search") {
      search() == nil && host.views[id]?.isHiddenOrHasHiddenAncestor == false
    }
    check((host.views[id] as? NSTextField)?.stringValue == "f海i")
    press("move")
    until("restored search") {
      search()?.searchField.window === window && search()?.searchField.stringValue == "f海i"
    }
    check(search()?.searchField !== field)
    check(host.focusMacNodeById(id, notifyEngine: true))
    until("before swap") { text("events") == "FBFSBFFF" }
    markSearch()
    publish("swap")
    until("active detail search") { search()?.searchField.placeholderString == "Find page" }
    check(!host.focusMacNodeById(id, notifyEngine: true))
    check(text("echo") == "Query: f海i" && host.fieldFocus == nil)
    func scopes() -> NSSegmentedControl? {
      window.toolbar?.items.compactMap { $0.view as? NSSegmentedControl }.first
    }
    check(scope() == nil)
    guard let choices = scopes(), choices.segmentCount == 2 else {
      let items = window.toolbar!.items.map { ($0.label, String(describing: $0.view)) }
      fatalError("expected one native selector with two segments in \(items)")
    }
    check(choices.label(forSegment: 1) == "All Collections")
    check(choices.selectedSegment == 0)
    check(choices.accessibilityLabel() == "Search in")
    let control = window.toolbar!.items.first { $0.view === choices }
    guard control?.label == "Search in", control?.toolTip == "Search in" else {
      fatalError("scope label \(control?.label ?? "-") tooltip \(control?.toolTip ?? "-")")
    }
    until("mounted page search") { search()?.searchField.window === window }
    // The other page's recent searches belong to its own field.
    check(recents().isEmpty)
    guard let local = find("local"), let page = search()?.searchField else {
      fatalError("page search")
    }
    guard let closed = scopes(), closed.window === window, closed.isEnabled else {
      fatalError("missing active scopes")
    }
    check(closed.isEnabled(forSegment: 0) && !closed.isEnabled(forSegment: 1))
    closed.selectedSegment = 1
    check(closed.sendAction(closed.action, to: closed.target) && closed.selectedSegment == 0)
    // A press settles a composition, so the scope becomes available on a timer.
    press("index")
    check(host.focusMacNodeById(local, notifyEngine: true))
    guard let edit = page.currentEditor() as? NSTextView else { fatalError("missing page editor") }
    edit.setMarkedText(
      "かな", selectedRange: NSRange(location: 2, length: 0),
      replacementRange: NSRange(location: 0, length: 0))
    until("available scope") { scopes()?.isEnabled(forSegment: 1) == true }
    check(text("chosen") == "current" && scopes()?.selectedSegment == 0)
    check(page.currentEditor() === edit && edit.markedRange().length == 2)
    guard let mounted = scopes() else { fatalError("missing available scopes") }
    mounted.selectedSegment = 1
    check(mounted.sendAction(mounted.action, to: mounted.target))
    until("selected scope") { text("chosen") == "all" }
    check(find("pending") != nil)
    check(scopes()?.selectedSegment == 1 && page.currentEditor() === edit)
    check(edit.hasMarkedText() && edit.markedRange().length == 2)
    edit.insertText("仮名", replacementRange: edit.markedRange())
    until("settled query") { host.snapshot?.text(local) == "仮名" }
    check(find("clear") == nil && find("add") == nil)
    press("finish")
    until("no matches") { find("clear") != nil && find("add") == nil }
    press("clear")
    until("empty collection") { find("add") != nil && find("clear") == nil }
    check(page.stringValue == "" && scopes()?.selectedSegment == 1)
    press("add")
    until("first item") { find("added") != nil && find("add") == nil }
    check(text("chosen") == "current" && scopes()?.selectedSegment == 0)
    press("swap")
    until("sidebar search") {
      search()?.searchField.window === window
        && search()?.searchField.placeholderString == "Find mail"
    }
    check(host.focusMacNodeById(id, notifyEngine: true))
    until("replacement focus") { text("events") == "FBFSBFFFF" }
    field.stringValue = "stale"
    field.delegate?.controlTextDidChange?(
      Notification(name: NSControl.textDidChangeNotification, object: field))
    field.delegate?.controlTextDidEndEditing?(
      Notification(name: NSControl.textDidEndEditingNotification, object: field))
    check(host.fieldFocus?.node == id && host.fieldFocus?.ending == false)
    press("block")
    until("drain late callback") { search()?.searchField.isEnabled == false }
    check(text("echo") == "Query: f海i" && text("events") == "FBFSBFFFF")
    for (width, left, right) in [(990, 0, 68), (990, 68, 0), (390, 68, 0), (990, 0, 0)] {
      window.setContentSize(NSSize(width: width, height: 688))
      checkSplit(width, left, right)
    }
    // The window has one shared editor. Each field sets it up before the first keystroke.
    press("block")
    until("unblocked search") { search()?.searchField.isEnabled == true }
    guard let prior = find("prior") else { fatalError("missing prose field") }
    check(host.focusMacNodeById(id, notifyEngine: true))
    until("strict toolbar search") { typing(search()?.searchField) == [true, false, false] }
    let query = search()?.searchField.stringValue
    choose("Clear Recent Searches")
    until("no recent searches") { recents().isEmpty }
    check(search()?.searchField.stringValue == query && text("echo") == "Query: f海i")
    check(host.focusMacNodeById(prior, notifyEngine: true))
    until("ordinary prose") { typing(host.views[prior] as? NSTextField) == [true, true, true] }
    check(window.makeFirstResponder(host))
    until("search in the page") {
      search() == nil && host.views[id]?.isHiddenOrHasHiddenAncestor == false
    }
    check(host.focusMacNodeById(id, notifyEngine: true))
    until("strict page search") { typing(host.views[id] as? NSTextField) == [true, false, false] }
  }
}
