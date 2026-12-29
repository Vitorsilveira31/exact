import AppKit

class MacInputArea: MacInputBase {
  private var command: String?
  private var inserted = ""

  private func editing<T>(_ kind: String?, _ action: () -> T) -> T {
    let previous = command
    command = kind ?? previous
    defer { command = previous }
    return action()
  }

  override func doCommand(by selector: Selector) {
    let kind: String? =
      switch NSStringFromSelector(selector) {
      case "deleteForward:": "deleteContentForward"
      case "deleteWordBackward:": "deleteWordBackward"
      case "deleteWordForward:": "deleteWordForward"
      case "deleteToBeginningOfLine:": "deleteSoftLineBackward"
      case "deleteToEndOfLine:": "deleteSoftLineForward"
      case "deleteToBeginningOfParagraph:": "deleteHardLineBackward"
      case "deleteToEndOfParagraph:": "deleteHardLineForward"
      case "insertNewline:", "insertNewlineIgnoringFieldEditor:", "insertLineBreak:":
        "insertLineBreak"
      case "transpose:": "insertTranspose"
      case "yank:": "insertFromYank"
      default: nil
      }
    editing(kind) { super.doCommand(by: selector) }
  }

  override func readSelection(from board: NSPasteboard, type: NSPasteboard.PasteboardType) -> Bool {
    editing(command ?? "insertFromPaste") { super.readSelection(from: board, type: type) }
  }

  override func paste(_ sender: Any?) {
    editing("insertFromPaste") { super.paste(sender) }
  }

  override func pasteAsPlainText(_ sender: Any?) {
    editing("insertFromPaste") { super.pasteAsPlainText(sender) }
  }

  override func cut(_ sender: Any?) { editing("deleteByCut") { super.cut(sender) } }

  override func performDragOperation(_ sender: NSDraggingInfo) -> Bool {
    editing("insertFromDrop") { super.performDragOperation(sender) }
  }

  override func changeSpelling(_ sender: Any?) {
    editing("insertReplacementText") { super.changeSpelling(sender) }
  }

  // AppKit puts smart quotes, dashes and automatic corrections in place here.
  override func handleTextCheckingResults(
    _ results: [NSTextCheckingResult], forRange range: NSRange, types: NSTextCheckingTypes,
    options: [NSSpellChecker.OptionKey: Any] = [:], orthography: NSOrthography, wordCount: Int
  ) {
    editing("insertReplacementText") {
      super.handleTextCheckingResults(
        results, forRange: range, types: types, options: options, orthography: orthography,
        wordCount: wordCount)
    }
  }

  override func setMarkedText(_ string: Any, selectedRange: NSRange, replacementRange: NSRange) {
    super.setMarkedText(string, selectedRange: selectedRange, replacementRange: replacementRange)
    // Confirming an unchanged candidate has no second edit to consume its replacement.
    inserted = ""
  }

  override func shouldChangeText(
    inRanges ranges: [NSValue], replacementStrings strings: [String]?
  ) -> Bool {
    guard super.shouldChangeText(inRanges: ranges, replacementStrings: strings) else {
      return false
    }
    if !writingValue { inserted = strings?.joined() ?? "" }
    return true
  }

  override func publishEdit(_ kind: String? = nil, data: String? = nil) {
    let kind = kind ?? (composition.cancelled ? "deleteCompositionText" : nil)
    if kind != nil { inserted = data ?? "" }
    defer { inserted = "" }
    editing(kind) { super.publishEdit(kind, data: data) }
  }

  func postEdit(_ host: SessionView, _ text: String) -> Bool {
    host.flushPendingFocusOut()
    guard let session = host.session, let scene = host.snapshot, let node = scene.node(nodeId),
      host.acceptsMacEditor(node, scene),
      (host.views[nodeId] as? NSScrollView)?.documentView === self
    else { return false }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: nodeId, generation: node.generation)
    let range = selectedRange()
    var caret = range
    _ = sourceForSelection(&caret)
    var kind = command ?? (inserted.isEmpty ? "deleteContentBackward" : "insertText")
    // A move inside the field inserts the text and then takes it from its old place.
    if inserted.isEmpty, kind == "insertFromDrop" { kind = "deleteByDrag" }
    let record = "\(kind)\n\(macReplacement(inserted, caret, text, macTextName(selectionWatch)))"
    inserted = ""
    let delivered = postAppNativeEventWithRequest(
      session, target, SceneNativeEvent.rangereplacement.rawValue, 0, record, scene)
    if delivered { selectionWatch.reported(range) }
    host.take()
    return delivered
  }
}

/// A large text that ends the caret's range goes by its size, so a paste is sent once.
func macReplacement(_ data: String, _ caret: NSRange, _ text: String, _ name: String = "")
  -> String
{
  var text = text
  let size = data.utf8.count
  var sent = "\(size)\n\(data)"
  if size > 1024 {
    // AppKit can keep the value as UTF-16.
    text.makeContiguousUTF8()
    if let end = text.utf16.index(
      text.startIndex, offsetBy: NSMaxRange(caret), limitedBy: text.endIndex),
      text[..<end].utf8.suffix(size).elementsEqual(data.utf8)
    {
      sent = "=\(size)\n"
    }
  }
  return "\(sent)\(caret.location) \(NSMaxRange(caret)) none measure\(name)\n\(text)"
}

@MainActor func macPostEdit(_ draft: any MacTextDraft, _ host: SessionView, _ value: String)
  -> Bool?
{
  guard !draft.changeOnly, let area = draft as? MacInputArea,
    let node = host.snapshot?.node(draft.nodeId), node.flags & SceneFlag.fieldMultiline != 0
  else { return nil }
  return area.postEdit(host, value)
}
