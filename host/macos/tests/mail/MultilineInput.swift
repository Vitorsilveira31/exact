extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String? { find(name).flatMap { host.snapshot?.text($0) } }
    func until(_ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > limit {
          fatalError(
            "input \(text("log") ?? "nil"), order \(text("order") ?? "nil"), count \(text("count") ?? "nil")"
          )
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    until { find("editor") != nil }
    let rich = (host.views[find("rich")!] as! SceneTextAreaScroll).textArea
    precondition(window.makeFirstResponder(rich))
    rich.selectAll(nil)
    let bold = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: .command,
      timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
      context: nil, characters: "b", charactersIgnoringModifiers: "b", isARepeat: false, keyCode: 11
    )!
    precondition(rich.performKeyEquivalent(with: bold))
    until { text("rich") == "**hello**" && macEditsSettled(host) }
    guard text("moves") == "insertReplacementText[**hello**]2:7;2:7;" else {
      fatalError("bold moves \(text("moves") ?? "nil")")
    }

    let area = (host.views[find("editor")!] as! SceneTextAreaScroll).textArea
    precondition(window.makeFirstResponder(area))
    let typing = NSRange(location: NSNotFound, length: 0)
    var expected = ""
    func check(_ value: String, _ events: String) {
      expected += events
      until { text("editor") == value && macEditsSettled(host) }
      guard text("log") == expected else { fatalError("input received \(text("log") ?? "nil")") }
    }
    area.insertText("🌊", replacementRange: typing)
    check("🌊", "insertText[🌊]2-2;")
    area.insertText("a", replacementRange: typing)
    area.insertText("b", replacementRange: typing)
    area.doCommand(by: #selector(NSResponder.deleteBackward(_:)))
    area.doCommand(by: #selector(NSResponder.insertNewline(_:)))
    check(
      "🌊a\n",
      "insertText[a]3-3;insertText[b]4-4;deleteContentBackward[-]3-3;insertLineBreak[\n]4-4;")
    area.setSelectedRange(NSRange(location: 2, length: 0))
    area.doCommand(by: #selector(NSResponder.deleteForward(_:)))
    check("🌊\n", "deleteContentForward[-]2-2;")
    let board = NSPasteboard.withUniqueName()
    defer { board.releaseGlobally() }
    until { area.editorUndo.groupingLevel == 0 }
    area.breakUndoCoalescing()
    precondition(board.setString("xy", forType: .string) && area.readSelection(from: board))
    check("🌊xy\n", "insertFromPaste[xy]4-4;")
    until { area.editorUndo.groupingLevel == 0 }
    area.undo(nil)
    check("🌊\n", "historyUndo[-]2-2;")
    area.redo(nil)
    check("🌊xy\n", "historyRedo[-]4-4;")

    area.setMarkedText(
      "に", selectedRange: NSRange(location: 1, length: 0), replacementRange: typing)
    area.setMarkedText(
      "にほん", selectedRange: NSRange(location: 3, length: 0), replacementRange: typing)
    check("🌊xyにほん\n", "marked[🌊xyに\n];marked[🌊xyにほん\n];")
    area.setMarkedText(
      "", selectedRange: NSRange(location: 0, length: 0), replacementRange: typing)
    check("🌊xy\n", "deleteCompositionText[-]4-4;")

    area.setSelectedRange(NSRange(location: 3, length: 1))
    area.setMarkedText(
      "仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: typing)
    area.insertText("", replacementRange: typing)
    check("🌊x\n", "marked[🌊x仮\n];deleteCompositionText[-]3-3;")
    area.insertText("y", replacementRange: typing)
    check("🌊xy\n", "insertText[y]4-4;")

    let both = (host.views[find("both")!] as! SceneTextAreaScroll).textArea
    area.setMarkedText(
      "한", selectedRange: NSRange(location: 1, length: 0), replacementRange: typing)
    precondition(window.makeFirstResponder(both))
    check("🌊xy한\n", "marked[🌊xy한\n];")
    precondition(window.makeFirstResponder(area))
    area.writingValue = true
    _ = area.shouldChangeText(
      inRanges: [NSValue(range: area.selectedRange())], replacementStrings: ["stale"])
    area.writingValue = false
    area.textStorage!.deleteCharacters(in: NSRange(location: 4, length: 1))
    area.didChangeText()
    check("🌊xy\n", "deleteContentBackward[-]4-4;")
    precondition(window.makeFirstResponder(both))
    for part in ["ㅎ", "하"] {
      both.setMarkedText(
        part, selectedRange: NSRange(location: 1, length: 0), replacementRange: typing)
    }
    both.insertText("한", replacementRange: typing)
    until { text("both") == "한" && macEditsSettled(host) }
    both.insertText("x", replacementRange: typing)
    until { text("both") == "한x" && macEditsSettled(host) }
    both.setSelectedRange(NSRange(location: 0, length: 0))
    until { text("order")?.hasSuffix("move[한x]0;") == true }
    guard text("count") == "4",
      text("order")
        == "marked[ㅎ];marked[하];insertText[한]1;move[한]1;insertText[한x]2;move[한x]2;move[한x]0;"
    else { fatalError("event order \(text("order") ?? "nil")") }

    let preview = (host.views[find("selection")!] as! SceneTextAreaScroll).textArea
    precondition(window.makeFirstResponder(preview))
    preview.setSelectedRange(NSRange(location: 1, length: 0))
    until { text("order")?.hasSuffix("move[abc]1;") == true }
    preview.insertText("z", replacementRange: typing)
    until { text("order")?.hasSuffix("move[azbc]2;") == true }
    precondition(window.makeFirstResponder(both))
    both.setSelectedRange(NSRange(location: 2, length: 0))
    for _ in 0..<1000 { both.insertText("s", replacementRange: typing) }
    until { text("count") == "1004" && macEditsSettled(host) }
    precondition(text("both") == "한x" + String(repeating: "s", count: 1000))

    // A handler that rewrites the text gets one report of the caret, with the text that is shown.
    let loud = (host.views[find("loud")!] as! SceneTextAreaScroll).textArea
    precondition(window.makeFirstResponder(loud))
    var caps = ""
    func shouted(_ value: String, _ events: String) {
      caps += events
      until { text("loud") == value && loud.string == value && macEditsSettled(host) }
      // The selection watch reports in the next turn. A second report would come then.
      var turned = false
      DispatchQueue.main.async { turned = true }
      until { turned && macEditsSettled(host) && text("caps")?.count ?? 0 >= caps.count }
      guard text("caps") == caps else { fatalError("rewritten \(text("caps") ?? "nil")") }
    }
    loud.insertText("ab", replacementRange: typing)
    shouted("AB", "insertText[ab]2;move[AB]2;")
    loud.insertText("Z", replacementRange: typing)
    shouted("ABZ", "insertText[Z]3;move[ABZ]3;")
    // The app can transform a candidate. The editor keeps it until confirmation.
    loud.setMarkedText(
      "x", selectedRange: NSRange(location: 1, length: 0), replacementRange: typing)
    caps += "marked[ABZx];"
    until { text("loud") == "ABZX" && text("caps") == caps && macEditsSettled(host) }
    precondition(loud.hasMarkedText() && loud.string == "ABZx")
    precondition(window.makeFirstResponder(both))
    until { loud.string == "ABZX" && macEditsSettled(host) }
    precondition(text("caps") == caps)
    precondition(window.makeFirstResponder(loud))
    loud.setSelectedRange(NSRange(location: 4, length: 0))
    until { macEditsSettled(host) }
    loud.setMarkedText(
      "x", selectedRange: NSRange(location: 1, length: 0), replacementRange: typing)
    caps += "marked[ABZXx];"
    until { text("loud") == "ABZXX" && text("caps") == caps && macEditsSettled(host) }
    loud.setMarkedText(
      "xy", selectedRange: NSRange(location: 2, length: 0), replacementRange: typing)
    caps += "marked[ABZXxy];"
    until { text("loud") == "ABZXXY" && text("caps") == caps && macEditsSettled(host) }
    precondition(loud.string == "ABZXxy" && loud.hasMarkedText())
    loud.insertText("a日", replacementRange: typing)
    shouted("ABZXA日", "insertText[a日]6;move[ABZXA日]6;")
    let long = String(repeating: "wide 🌊 ", count: 12_500)
    precondition(board.clearContents() != 0 && board.setString(long, forType: .string))
    let start = Date()
    precondition(loud.readSelection(from: board))
    until { text("loud") == "ABZXA日" + long.uppercased() && macEditsSettled(host) }
    NSLog(
      "pasted %d characters in %.0f ms", long.utf16.count, Date().timeIntervalSince(start) * 1000)
    precondition(text("size") == "\(long.utf16.count)")
    let paste = macReplacement(long, NSRange(location: 2 + long.utf16.count, length: 0), "🌊" + long)
    guard paste.utf8.count < long.utf8.count + 64 else { fatalError("a paste is sent twice") }
    guard macReplacement(long, NSRange(location: 2, length: 0), "🌊" + long).contains(long + "2 2")
    else { fatalError("a paste that ends elsewhere is not sent") }

    // The edits that AppKit makes have the names of a browser.
    precondition(window.makeFirstResponder(area))
    area.selectAll(nil)
    area.insertText("teh cat sat", replacementRange: typing)
    check("teh cat sat", "insertText[teh cat sat]11-11;")
    area.setSelectedRange(NSRange(location: 0, length: 3))
    area.changeSpelling(SpellingChoice())
    check("the cat sat", "insertReplacementText[the]3-3;")
    // AppKit inserts the dropped text and then takes it from its old place.
    area.smartInsertDeleteEnabled = false
    area.setSelectedRange(NSRange(location: 0, length: 4))
    board.clearContents()
    precondition(board.setString("the ", forType: .string))
    let end = area.firstRect(
      forCharacterRange: NSRange(location: 11, length: 0), actualRange: nil)
    let drag = FieldDrag(
      window, board, area, window.convertPoint(fromScreen: NSPoint(x: end.minX + 2, y: end.midY)))
    // A drag that begins in the view leaves its ranges here. Only then does a drop move the text.
    let shared = area.value(forKey: "sharedData") as! NSObject
    _ = shared.perform(
      Selector(("setDragAndDropCharRanges:")), with: [NSValue(range: area.selectedRange())])
    guard area.draggingEntered(drag) != [], area.draggingUpdated(drag) != [],
      area.prepareForDragOperation(drag), area.performDragOperation(drag)
    else { fatalError("the field took no drop") }
    area.concludeDragOperation(drag)
    check("cat satthe ", "insertFromDrop[the ]15-15;deleteByDrag[-]7-11;")
    // The answer of the spelling server comes in a later turn.
    area.isAutomaticQuoteSubstitutionEnabled = true
    area.selectAll(nil)
    area.insertText("a", replacementRange: typing)
    check("a", "insertText[a]1-1;")
    for part in [" ", "\"", "b", " "] { area.insertText(part, replacementRange: typing) }
    expected += "insertText[ ]2-2;insertText[\"]3-3;insertText[b]4-4;insertText[ ]5-5;"
    check("a “b ", "insertReplacementText[“]5-5;")
  }
}

/// The spelling menu asks its sender for the chosen word.
private final class SpellingChoice: NSObject {
  @objc func selectedCell() -> Any? { NSTextFieldCell(textCell: "the") }
}

private final class FieldDrag: NSObject, NSDraggingInfo {
  let draggingPasteboard: NSPasteboard
  let draggingSource: Any?
  let draggingLocation: NSPoint
  weak var draggingDestinationWindow: NSWindow?
  let draggingSourceOperationMask: NSDragOperation = [.move, .copy, .generic]
  let draggingSequenceNumber = 7
  var draggedImageLocation: NSPoint { draggingLocation }
  var draggedImage: NSImage? { nil }
  var draggingFormation = NSDraggingFormation.default
  var animatesToDestination = false
  var numberOfValidItemsForDrop = 1
  var springLoadingHighlight: NSSpringLoadingHighlight { .none }

  init(_ window: NSWindow, _ board: NSPasteboard, _ source: NSView, _ point: NSPoint) {
    (draggingDestinationWindow, draggingPasteboard) = (window, board)
    (draggingSource, draggingLocation) = (source, point)
  }

  func slideDraggedImage(to _: NSPoint) {}
  func resetSpringLoading() {}
  func enumerateDraggingItems(
    options _: NSDraggingItemEnumerationOptions, for _: NSView?, classes _: [AnyClass],
    searchOptions _: [NSPasteboard.ReadingOptionKey: Any],
    using _: (NSDraggingItem, Int, UnsafeMutablePointer<ObjCBool>) -> Void
  ) {}
}
