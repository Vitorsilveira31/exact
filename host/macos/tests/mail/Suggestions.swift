// Observe the AppKit notification boundary without changing the computer's VoiceOver settings.
@MainActor enum NSAccessibility {
  static func post(
    element: Any, notification: AppKit.NSAccessibility.Notification,
    userInfo: [AppKit.NSAccessibility.NotificationUserInfoKey: Any]
  ) {
    precondition(notification == .announcementRequested)
    (element as! TestWindow).announcements.append(userInfo[.announcement] as! String)
  }
}
final class TestWindow: NSWindow { var announcements = [String]() }

enum SceneKind: UInt32 { case box }
enum SceneFlag {
  static let disabled: UInt32 = 1
  static let authoredInert: UInt32 = 2
}
struct ExactSceneNode {
  var node: UInt32 = 7
  var generation: UInt32 = 1
  var flags: UInt32 = 0
  var kind: UInt32 = 0
}
struct ExactSceneFieldHints {
  let max_length_plus_one, editor_events: UInt32
}
enum Row { case fieldhints }
final class Snapshot {
  var limit: UInt32 = 0
  func row<T>(_ id: UInt32, _ row: Row) -> T? {
    ExactSceneFieldHints(max_length_plus_one: limit, editor_events: 0) as? T
  }
  var revision: UInt64 = 1
  var generation: UInt32 = 1
  var header: Snapshot { self }
  var options: [UInt32] = [3, 4, 5]
  func parent(_ id: UInt32) -> Int64 { id == 7 ? 0 : -1 }
  func children(_ id: UInt32) -> [UInt32] { id == 0 ? [7, 2] : options }
  func subtree(_ roots: [UInt32]) -> [UInt32] { roots }
  func node(_ id: UInt32) -> ExactSceneNode? {
    ExactSceneNode(node: id, generation: id == 7 ? generation : 1, flags: id == 4 ? 1 : 0)
  }
  func option(_ id: UInt32) -> (value: String, name: String?) {
    (id == 3 ? "東京" : id == 4 ? "N1" : "N2", nil)
  }
  func text(_ id: UInt32) -> String { id == 3 ? "東京" : id == 4 ? "JLPT N1" : "JLPT N2" }
}
func suggestion(_ scene: Snapshot, _ id: UInt32) -> String {
  id == 7 || id == 2 ? "tags" : id == 3 ? "とうきょう" : ""
}
struct Visit {
  var node, generation: UInt32
  var ending = false
}
@MainActor func appSearchField(_ host: SessionView, _ id: UInt32) -> NSTextField? {
  host.search
}
@MainActor final class Toolbar: NSObject, NSToolbarDelegate {
  let item = NSSearchToolbarItem(itemIdentifier: .init("search"))
  func toolbarDefaultItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
    [item.itemIdentifier]
  }
  func toolbarAllowedItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
    [item.itemIdentifier]
  }
  func toolbar(
    _ toolbar: NSToolbar, itemForItemIdentifier id: NSToolbarItem.Identifier,
    willBeInsertedIntoToolbar flag: Bool
  ) -> NSToolbarItem? { item }
}

NSApplication.shared.setActivationPolicy(.prohibited)
let window = TestWindow(
  contentRect: NSRect(x: 100, y: 300, width: 520, height: 260),
  styleMask: [.titled, .resizable], backing: .buffered, defer: false)
let host = SessionView()
let unlisted = SceneTextField(nodeId: 8, frame: NSRect(x: 10, y: 120, width: 240, height: 26))
unlisted.host = host
window.contentView!.addSubview(unlisted)
precondition(window.makeFirstResponder(unlisted))
precondition(MacSuggestions.attached(to: unlisted) == nil)
let plain = SceneTextField(nodeId: 7, frame: NSRect(x: 10, y: 200, width: 240, height: 26))
plain.host = host
window.contentView!.addSubview(plain)
let search = MacHeaderSearch(host, ExactSceneNode())
host.search = search
let delegate = Toolbar()
delegate.item.searchField = search
let toolbar = NSToolbar(identifier: "test")
toolbar.delegate = delegate
window.toolbar = toolbar
toolbar.isVisible = true
window.layoutIfNeeded()
for field in [plain, search] as [NSTextField] {
  let scene = host.snapshot!
  window.announcements = []
  scene.generation = 1
  scene.options = [3, 4, 5]
  host.changes = []
  host.submissions = []
  if field === search { delegate.item.beginSearchInteraction() }
  precondition(window.makeFirstResponder(field))
  let editor = field.currentEditor() as! NSTextView
  let down = #selector(NSResponder.moveDown(_:))
  let up = #selector(NSResponder.moveUp(_:))
  let enter = #selector(NSResponder.insertNewline(_:))
  let escape = #selector(NSResponder.cancelOperation(_:))
  let list = MacSuggestions.attached(to: field)!
  list.refresh()
  precondition(list.rows.count == 3 && list.rows[1].disabled)
  precondition(window.announcements == ["3 suggestions"])
  let cell = list.tableView(list, viewFor: nil, row: 0)!
  let labels = (cell.subviews[0] as! NSStackView).arrangedSubviews as! [NSTextField]
  precondition(labels.count == 2)
  for label in labels {
    precondition(label.maximumNumberOfLines == 1 && label.lineBreakMode == .byTruncatingTail)
  }
  editor.doCommand(by: enter)
  precondition(host.submissions == [7] && host.changes.isEmpty)
  host.submissions = []
  editor.doCommand(by: down)
  precondition(window.announcements.last == "東京 とうきょう")
  precondition(list.highlight == 0 && editor.string.isEmpty)
  editor.doCommand(by: down)
  precondition(list.highlight == 2 && editor.string.isEmpty)
  precondition(window.announcements.last == "JLPT N2")
  editor.doCommand(by: up)
  precondition(list.highlight == 0 && host.changes.isEmpty)
  window.setContentSize(NSSize(width: field === search ? 540 : 680, height: 300))
  window.layoutIfNeeded()
  list.refresh()
  precondition(window.firstResponder === editor && list.window?.parent === window)
  let anchor = window.convertToScreen(field.convert(field.bounds, to: nil))
  precondition(abs(list.window!.frame.maxY - anchor.minY + 3) < 2)
  scene.options.reverse()
  scene.revision += 1
  list.refresh()
  precondition(list.highlight == 2)
  scene.options.removeLast()
  scene.revision += 1
  editor.doCommand(by: enter)
  precondition(host.changes.isEmpty && host.submissions == [7] && list.window == nil)
  host.submissions = []
  editor.insertText("J", replacementRange: NSRange(location: 0, length: 0))
  list.refresh()
  precondition(list.highlight == nil)
  @MainActor func click(_ row: Int) {
    list.window!.contentView!.layoutSubtreeIfNeeded()
    let rect = list.rect(ofRow: row)
    let point = list.convert(NSPoint(x: rect.midX, y: rect.midY), to: nil)
    let panel = list.window!
    let event = NSEvent.mouseEvent(
      with: .leftMouseDown, location: point,
      modifierFlags: [], timestamp: 0, windowNumber: panel.windowNumber,
      context: nil, eventNumber: 1, clickCount: 1, pressure: 1)!
    panel.contentView!.hitTest(point)!.mouseDown(with: event)
  }
  host.changes = []
  click(1)
  precondition(host.changes.isEmpty)
  scene.limit = 2
  editor.doCommand(by: down)
  editor.doCommand(by: enter)
  precondition(editor.string == "N2" && host.changes == ["N2"] && host.submissions.isEmpty)
  scene.limit = 0
  editor.insertText("J", replacementRange: NSRange(location: 0, length: 2))
  window.announcements = []
  editor.insertText("new", replacementRange: NSRange(location: 0, length: 1))
  list.refresh()
  precondition(list.window == nil && window.announcements == ["No suggestions"])
  editor.doCommand(by: enter)
  precondition(host.submissions == [7] && host.changes.last == "new")
  host.submissions = []
  scene.options.append(3)
  editor.insertText("とう", replacementRange: NSRange(location: 0, length: 3))
  list.refresh()
  precondition(list.rows.count == 1)
  editor.keyDown(
    with: NSEvent.keyEvent(
      with: .keyDown, location: .zero,
      modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber,
      context: nil, characters: "\u{1b}", charactersIgnoringModifiers: "\u{1b}",
      isARepeat: false, keyCode: 53)!)
  precondition(editor.string == "とう" && !list.handle(escape))
  editor.insertText("と", replacementRange: NSRange(location: 0, length: 2))
  editor.doCommand(by: down)
  precondition(list.highlight == 0)
  editor.setMarkedText(
    "とう", selectedRange: NSRange(location: 1, length: 0),
    replacementRange: NSRange(location: 0, length: 1))
  precondition(editor.hasMarkedText())
  for key in [down, up, escape, enter] {
    precondition(!(field as! any MacSingleLine).handleLineCommand(key, in: editor))
  }
  editor.unmarkText()
  list.refresh()
  let before = host.changes.count
  click(0)
  precondition(editor.string == "東京" && host.changes.count == before + 1)
  editor.insertText("JL", replacementRange: NSRange(location: 0, length: 2))
  editor.doCommand(by: down)
  scene.generation += 1
  editor.doCommand(by: enter)
  precondition(editor.string == "JL" && host.submissions == [7])
  list.refresh()
  precondition(list.window == nil && MacSuggestions.attached(to: field) == nil)
  precondition(window.makeFirstResponder(nil))
}

host.snapshot!.generation = 1
delegate.item.beginSearchInteraction()
precondition(window.makeFirstResponder(search))
let openList = MacSuggestions.attached(to: search)!
precondition(openList.window != nil)
search.retireFocus(detaching: true)
precondition(openList.window == nil && MacSuggestions.attached(to: search) == nil)

let observer = autoreleasepool {
  let field = SceneTextField(nodeId: 7, frame: .zero)
  return MacSuggestions(field, 1).observer!
}
precondition(!CFRunLoopObserverIsValid(observer))
