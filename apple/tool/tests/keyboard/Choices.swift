import UIKit

enum SceneKind: UInt32 { case box }
enum SceneFlag {
  static let disabled: UInt32 = 1
  static let authoredInert: UInt32 = 2
}
struct Row {
  var kind: UInt32 = 0
  var flags: UInt32 = 0
  var generation: UInt32 = 1
}
final class Snapshot {
  var generation: UInt32 = 1
  var fieldGeneration: UInt32 = 1
  func parent(_ id: UInt32) -> Int64 { id == 1 ? 0 : -1 }
  func children(_ id: UInt32) -> [UInt32] { id == 0 ? [1, 2] : [3, 4] }
  func subtree(_ roots: [UInt32]) -> [UInt32] { roots }
  func node(_ id: UInt32) -> Row? {
    Row(flags: id == 3 ? 1 : 0, generation: id == 1 ? fieldGeneration : generation)
  }
  func option(_ id: UInt32) -> (value: String, name: String?) { ("東京", nil) }
  func text(_ id: UInt32) -> String { "東京都" }
}
func suggestion(_ scene: Snapshot, _ id: UInt32) -> String { id <= 2 ? "cities" : "とうきょう" }

final class SessionView: UIView {
  let snapshot: Snapshot? = Snapshot()
  var views = [UInt32: UIView]()
  func observe(_ field: UITextField) { observations += 1 }
  var observations = 0
  var changes = 0
  func editorChanged(_ field: UITextField) { changes += 1 }
  var edits = [String]()
  func textInputPermitsEdit(_ field: UITextField, replacing: (NSRange, String)? = nil) -> Bool {
    true
  }
  func edit(_ field: UITextField) { edits.append(field.text!) }
}

final class Editor: UISearchTextField {
  override var isFirstResponder: Bool { true }
  var composing = false
  override var markedTextRange: UITextRange? {
    composing ? textRange(from: beginningOfDocument, to: endOfDocument) : nil
  }
}

@main @MainActor
struct Check {
  static func main() {
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    let controller = UIViewController()
    window.rootViewController = controller
    let field = Editor(frame: CGRect(x: 20, y: 90, width: 320, height: 44))
    controller.view.addSubview(field)
    window.isHidden = false
    let host = SessionView()
    controller.view.addSubview(host)
    host.views[1] = field
    field.tag = 1
    field.text = "とう"
    watchSuggestions(host, field)
    let action = field.actions(forTarget: host, forControlEvent: .editingDidBegin)!.first!
    _ = host.perform(NSSelectorFromString(action), with: field)
    let table = window.subviews.compactMap { $0 as? FieldSuggestions }.first!
    let path = IndexPath(row: 0, section: 0)
    precondition(table.numberOfRows(inSection: 0) == 1)
    window.layoutIfNeeded()
    let cell = table.cellForRow(at: path)!
    precondition(cell.textLabel?.text == "東京都" && cell.detailTextLabel?.text == "とうきょう")
    precondition(cell.detailTextLabel!.frame.minY >= cell.textLabel!.frame.maxY)
    table.position(CGRect(x: 0, y: 378, width: 320, height: 44), top: 50, bottom: 508)
    precondition(table.frame.maxY == 378 && table.frame.height == 56)
    table.position(CGRect(x: 0, y: 165, width: 320, height: 44), top: 0, bottom: 150)
    precondition(table.frame.maxY == 150 && table.frame.height == 56)
    func key(_ input: String) {
      let command = controller.keyCommands!.first { $0.input == input }!
      _ = field.perform(command.action, with: command)
    }
    func down() {
      key(UIKeyCommand.inputDownArrow)
      precondition(table.indexPathForSelectedRow == path && field.text == "とう")
    }
    down()
    field.composing = true
    let deadline = Date(timeIntervalSinceNow: 1)
    while table.window != nil && Date() < deadline {
      RunLoop.main.run(mode: .default, before: deadline)
    }
    precondition(table.window == nil, "marked text kept commands")
    precondition(controller.keyCommands?.contains { $0.input == "\r" } != true)
    precondition(host.edits.isEmpty)
    field.composing = false
    refreshSuggestions(host)
    down()
    host.snapshot!.fieldGeneration += 1
    key("\r")
    precondition(host.edits.isEmpty, "replaced field accepted Return")
    refreshSuggestions(host)
    host.views[1] = UITextField()
    table.tableView(table, didSelectRowAt: path)
    precondition(host.edits.isEmpty, "retired editor accepted tap")
    host.views[1] = field
    refreshSuggestions(host)
    down()
    host.snapshot!.generation += 1
    key("\r")
    precondition(host.edits.isEmpty)
    refreshSuggestions(host)
    down()
    key("\r")
    precondition(field.text == "東京" && host.edits == ["東京"])
    field.text = "とう"
    refreshSuggestions(host)
    table.tableView(table, didSelectRowAt: path)
    precondition(host.edits == ["東京", "東京"])
    precondition(host.changes == 2 && host.observations == 2, "missing editor changes")
    field.text = "とう"
    refreshSuggestions(host)
    down()
    retireSuggestions(host, field)
    precondition(table.window == nil && controller.keyCommands?.isEmpty != false)
    _ = host.perform(NSSelectorFromString(action), with: field)
    let reopened = window.subviews.compactMap { $0 as? FieldSuggestions }.first!
    key(UIKeyCommand.inputDownArrow)
    host.dispose()
    precondition(
      reopened.window == nil && controller.keyCommands?.isEmpty != false, "disposed table")
    print("passed")
  }
}

@MainActor func beginHatchDispose(_ host: SessionView) -> Bool { true }
@MainActor func selectionObserver(_ field: UITextField) -> SessionView? {
  field.superview?.subviews.compactMap { $0 as? SessionView }.first
}
