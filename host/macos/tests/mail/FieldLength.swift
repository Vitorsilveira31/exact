struct MacFieldHints {
  let correctionOff, substitutionsOff, spellingOff: UInt32
}
protocol MacBorderSurface {}
struct MacBorderLayers {
  func layout(_ view: NSView) {}
}
func macMenuTitle(_ name: String) -> String { name }
struct ExactSceneFieldHints {
  let content: UInt32 = 0
  let max_length_plus_one, editor_events: UInt32
}
enum Row { case fieldhints }
typealias Snapshot = Scene
struct Scene {
  var limit: UInt32 = 0
  var events: UInt32 = 0
  func row<T>(_ id: UInt32, _ row: Row) -> T? {
    limit == 0 ? nil : ExactSceneFieldHints(max_length_plus_one: limit, editor_events: events) as? T
  }
}

final class FieldViews { var recipients: AnyObject? }
final class SessionView {
  var views: [UInt32: NSView] = [:]
  let session: Int? = 1
  var fieldViews = FieldViews()
  var snapshot: Scene? = Scene()
  var changes: [String] = []
  var ends: [String] = []
  var submitted: [String] = []
  func deliverMarked(_ field: any MacTextDraft, _ generation: UInt32, _ text: String) -> Bool {
    true
  }
  func compositionGeneration(_ field: any MacTextDraft) -> UInt32? { 1 }
  func mounts(_ field: any MacTextDraft) -> Bool { true }
  func flushPendingFocusOut() {}
  @MainActor func deliverComposition(
    _ field: any MacTextDraft, _ generation: UInt32, _ text: String, _ data: String,
    heard: Bool
  ) { ends.append(data) }
  func deliverFieldText(nodeId: UInt32, value: String) -> Bool {
    changes.append(value)
    return true
  }
  func deliverFieldFocus(nodeId: UInt32, focused: Bool) {}
  func noteFieldBlur(_ node: UInt32) {}
  func readsField(_ id: UInt32) -> Bool { true }
  func prepareFieldTraversal(_ command: Selector, editor: NSTextView) {}
  func deliverFieldSubmit(nodeId: UInt32) { submitted.append(changes.last ?? "") }
}

NSApplication.shared.setActivationPolicy(.prohibited)
let frame = NSRect(x: 0, y: 0, width: 240, height: 28)
let window = NSWindow(contentRect: frame, styleMask: .borderless, backing: .buffered, defer: true)
let host = SessionView()
let none = NSRange(location: NSNotFound, length: 0)
let other = NSTextField(frame: frame)
window.contentView!.addSubview(other)

@MainActor func check(_ field: NSView & MacTextDraft, _ editor: () -> NSTextView) {
  func expect(_ text: String, _ changes: [String], _ step: String, caret: Int? = nil) {
    let editor = editor()
    let state = "\(type(of: field)), \(step): \(editor.string), \(host.changes)"
    precondition(field.draftText == text && host.changes == changes, state)
    precondition(caret == nil || editor.selectedRange() == NSRange(caret!..<caret!), state)
    // Edits in one pass of the run loop share an Undo step.
    _ = RunLoop.main.run(mode: .default, before: Date())
    host.changes = []
  }
  func start(_ text: String, _ limit: Int, _ selected: Range<Int>? = nil) -> NSTextView {
    field.applyControlledValue(text)
    host.snapshot!.limit = UInt32(limit + 1)
    precondition(window.makeFirstResponder(field))
    let end = text.utf16.count
    let editor = editor()
    editor.setSelectedRange(NSRange(selected ?? end..<end))
    host.changes = []
    host.ends = []
    return editor
  }
  func undo(_ editor: NSTextView) {
    if let area = editor as? SceneTextAreaView {
      area.undo(nil)
    } else {
      editor.undoManager!.undo()
    }
  }
  func redo(_ editor: NSTextView) {
    if let area = editor as? SceneTextAreaView {
      area.redo(nil)
    } else {
      editor.undoManager!.redo()
    }
  }

  var editor = start("", 4)
  for key in ["a", "b", "c", "d", "e", "f"] { editor.insertText(key, replacementRange: none) }
  expect("abcd", ["a", "ab", "abc", "abcd"], "typed past the limit", caret: 4)

  editor = start("a12z", 4, 1..<3)
  let board = NSPasteboard.withUniqueName()
  board.setString("XYZW", forType: .string)
  _ = editor.readSelection(from: board, type: .string)
  expect("aXYz", ["aXYz"], "pasted past the limit", caret: 3)
  undo(editor)
  expect("a12z", ["a12z"], "undid the paste")
  redo(editor)
  expect("aXYz", ["aXYz"], "redid the paste")

  for (text, scalar, whole) in [
    ("Aか\u{3099}", "Aか", "A"), ("👍🏽", "👍", ""), ("🇯🇵", "🇯", ""),
    ("👩‍🔬", "👩", ""), ("か\u{3099}X", "か\u{3099}", "か\u{3099}"),
  ] {
    for (events, kept) in [(0, scalar), (32, whole)] {
      host.snapshot!.events = UInt32(events)
      editor = start("a12z", 4, 1..<3)
      board.clearContents()
      board.setString(text, forType: .string)
      _ = editor.readSelection(from: board, type: .string)
      let value = "a" + kept + "z"
      expect(value, [value], "paste \(text) at \(events)", caret: 1 + kept.utf16.count)
    }
  }
  host.snapshot!.events = 0

  editor = start("abc", 4)
  editor.insertText("😀", replacementRange: none)
  expect("abc", [], "half a character has no room")

  editor = start("abcdef", 4, 2..<3)
  expect("abcdef", [], "the app can assign more")
  editor.insertText("x", replacementRange: none)
  expect("abdef", ["abdef"], "a key replaced a selection past the limit", caret: 2)
  undo(editor)
  expect("abcdef", ["abcdef"], "undid the replacement")
  editor.setSelectedRange(NSRange(2..<2))
  editor.deleteBackward(nil)
  expect("acdef", ["acdef"], "a person can shorten it", caret: 1)

  editor = start("abcd", 4)
  // `setRangeText("xyz", 0, 1)`
  var pending: TextReplacement?
  let command: [(UInt32, UInt32)] = [
    (61, 7), (62, 0), (63, 1), (64, 120), (64, 121), (64, 122), (65, 0),
  ]
  for (kind, argument) in command {
    TextReplacement.consume(&pending, kind, argument) { $0.apply(to: editor) }
  }
  expect("xyzbcd", ["xyzbcd"], "the app can replace text past the limit")
  editor.insertText("w", replacementRange: NSRange(0..<0))
  expect("xyzbcd", [], "a person cannot add to it")

  // A password field takes no marked text.
  guard !(field is NSSecureTextField) else { return }
  for how in ["commit", "unmark", "blur"] + (field is NSTextField ? ["held"] : []) {
    editor = start("az", 4, 1..<1)
    for text in ["n", "ni", "nihao"] {
      editor.setMarkedText(
        text, selectedRange: NSRange(text.utf16.count..<text.utf16.count), replacementRange: none)
    }
    expect("anihaoz", [], "\(how): marked text stays whole")
    switch how {
    case "commit": editor.insertText("nihao", replacementRange: none)
    case "unmark": editor.unmarkText()
    case "held":
      // A blur in which the input method commits by itself while the field holds its report back.
      field.writingValue = true
      editor.insertText("nihao", replacementRange: none)
      field.writingValue = false
      fallthrough
    default: precondition(window.makeFirstResponder(other))
    }
    precondition(host.ends == ["ni"], "\(how): \(host.ends)")
    if how == "blur" || how == "held" {
      let state = "\(type(of: field)), \(how): \(field.draftText), \(host.changes)"
      precondition(field.draftText == "aniz" && host.changes == ["aniz"], state)
      continue
    }
    if !(field is NSTextView) { editor.doCommand(by: #selector(NSResponder.insertNewline(_:))) }
    expect("aniz", ["aniz"], "\(how): cut the composition", caret: 3)
    undo(editor)
    expect("az", ["az"], "\(how): undid the composition")
  }

  host.snapshot!.limit = 0
  editor = start("abc", -1)
  editor.insertText("defgh", replacementRange: none)
  expect("abcdefgh", ["abcdefgh"], "no limit")
}

let plain = SceneTextField(nodeId: 7, frame: frame)
let secure = SceneSecureTextField(nodeId: 7, frame: frame)
plain.host = host
secure.host = host
for field in [plain, secure] as [NSTextField & MacSingleLine] {
  window.contentView!.addSubview(field)
  check(field) { field.activeEditor! }
  host.snapshot!.limit = 5
  field.cell!.setAccessibilityValue("spoken")
  precondition(field.draftText == "spok", "an assistive edit: \(field.draftText)")
  precondition(window.makeFirstResponder(other))
  field.cell!.setAccessibilityValue("written")
  precondition(field.draftText == "writ", "an assistive edit without focus: \(field.draftText)")
}
precondition(host.submitted == ["aniz", "aniz"], "\(host.submitted)")
let area = MacLimitedArea(nodeId: 7, frame: frame)
area.host = host
window.contentView!.addSubview(area)
check(area) { area }
// AppKit types into the first of several selected ranges, and the limit counts that range alone.
area.applyControlledValue("a12b34")
host.snapshot!.limit = 6
precondition(window.makeFirstResponder(area))
area.setSelectedRanges(
  [NSRange(1..<3), NSRange(4..<6)].map(NSValue.init(range:)), affinity: .downstream,
  stillSelecting: false)
area.insertText("xyz", replacementRange: none)
precondition(area.string == "axb34", area.string)

let recipients = SceneRecipientField.mount(8, in: host).0 as! SceneRecipientField
recipients.frame = frame
recipients.isEditable = true
host.views[8] = recipients
host.snapshot!.limit = 13
window.contentView!.addSubview(recipients)
precondition(window.makeFirstResponder(recipients))
let tokens = recipients.currentEditor() as! NSTextView
for key in ["a@b.c", ",", "d", "@", "e", ".", "f", "g"] {
  tokens.insertText(key, replacementRange: tokens.selectedRange())
}
@MainActor func checkRecipients(_ last: String) {
  let value = "a@b.c, " + last
  precondition(host.changes.last == value, String(describing: host.changes.last))
  precondition(tokens.string == "\u{fffc}" + last, tokens.string)
  _ = RunLoop.main.run(mode: .default, before: Date())
}
checkRecipients("d@e.f")
tokens.breakUndoCoalescing()
tokens.setSelectedRange(NSRange(3..<4))
let addresses = NSPasteboard.withUniqueName()
addresses.setString("xyz", forType: .string)
_ = tokens.readSelection(from: addresses, type: .string)
addresses.releaseGlobally()
checkRecipients("d@x.f")
tokens.undoManager!.undo()
precondition(recipients.commitDraft(to: host, id: 8))
checkRecipients("d@e.f")

// A delimiter finishes the second token. Only separators between addresses are published.
tokens.setSelectedRange(NSRange(6..<6))
tokens.insertText(",", replacementRange: none)
tokens.insertText("g", replacementRange: none)
let token = "\u{fffc}"
precondition(tokens.string == token + token && host.changes.last == "a@b.c, d@e.f")

// AppKit omits a whitespace-only draft from objectValue. Its neighbours still count.
host.snapshot!.limit = 18
tokens.setSelectedRange(NSRange(1..<1))
tokens.insertText(" ", replacementRange: none)
tokens.insertText("ab", replacementRange: none)
tokens.insertText("cdef", replacementRange: none)
precondition(tokens.string == token + " abc" + token, tokens.string)
precondition(host.changes.last == "a@b.c, abc, d@e.f")

// A smaller limit can leave even the unselected part too long.
host.snapshot!.limit = 5
tokens.setSelectedRange(NSRange(2..<3))
tokens.insertText("x", replacementRange: none)
precondition(tokens.string == token + " bc" + token, tokens.string)
precondition(host.changes.last == "a@b.c, bc, d@e.f")
tokens.setSelectedRange(NSRange(0..<4))
tokens.insertText("x", replacementRange: none)
precondition(tokens.string == token && host.changes.last == "d@e.f")

host.snapshot!.limit = 13
tokens.setSelectedRange(NSRange(0..<0))
tokens.insertText(" ", replacementRange: none)
tokens.insertText("abcdefg", replacementRange: none)
precondition(tokens.string == " abcde" + token, tokens.string)
precondition(host.changes.last == "abcde, d@e.f")
