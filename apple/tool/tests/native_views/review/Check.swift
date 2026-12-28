import AppKit
import ExactAppModules

// Like the search field, keep the editor's text history separate from the window.
final class Search: NSTextView {
  let edits = UndoManager()
  override var undoManager: UndoManager? { edits }
}

@main
struct Check {
  @MainActor static func main() {
    _ = NSApplication.shared
    var requests: [String] = []
    func finishEvent(_ history: UndoManager) {
      let deadline = Date(timeIntervalSinceNow: 2)
      while history.groupingLevel > 0 {
        precondition(Date() < deadline)
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
    }

    func mount(_ token: String) -> (NSWindow, ReviewUndo) {
      let window = NSWindow(
        contentRect: NSRect(x: 0, y: 0, width: 300, height: 100),
        styleMask: [.titled], backing: .buffered, defer: false)
      let events = ExactNativeEvents(
        emit: { _, payload in
          precondition(payload.contains("\"requested\""))
          requests.append(payload)
        }, onIntrinsicSize: { _ in })
      let undo = ReviewUndo(events: events)
      undo.update(.init(actionName: "Grade", available: true, token: token))
      window.contentView!.addSubview(undo.view)
      finishEvent(window.undoManager!)
      return (window, undo)
    }

    let (first, review) = mount("old")
    let (second, other) = mount("second")
    let history = first.undoManager!
    func update(_ available: Bool) {
      review.update(.init(actionName: "Grade", available: available, token: "first"))
    }
    update(true)
    update(true)
    finishEvent(history)
    update(true)
    review.request("old")
    precondition(requests.isEmpty && history.undoActionName == "Grade")
    let editor = Search(frame: first.contentView!.bounds)
    editor.allowsUndo = true
    first.contentView!.addSubview(editor)
    precondition(first.makeFirstResponder(editor))
    editor.insertText("Search", replacementRange: NSRange(location: 0, length: 0))
    editor.undoManager!.undo()
    precondition(editor.string.isEmpty && requests.isEmpty)
    precondition(first.makeFirstResponder(nil))
    precondition(review.keyView === review.view)
    history.undo()
    precondition(review.keyView === review.view && !history.canRedo)
    // Contract declines the first request without sending another update.
    let deadline = Date(timeIntervalSinceNow: 2)
    while !history.canUndo {
      precondition(Date() < deadline)
      _ = RunLoop.main.run(mode: .default, before: deadline)
    }
    finishEvent(history)
    history.undo()
    update(false)
    precondition(review.keyView == nil)
    precondition(requests.count == 2 && requests.allSatisfy { $0.contains("first") })
    precondition(!history.canUndo)
    precondition(second.undoManager!.undoActionName == "Grade")
    other.view.removeFromSuperview()
    precondition(!second.undoManager!.canUndo)
    second.contentView!.addSubview(other.view)
    second.undoManager!.undo()
    precondition(requests.count == 3 && requests[2].contains("second"))

    let unrelated = NSObject()
    update(true)
    finishEvent(history)
    var edits = 0
    history.registerUndo(withTarget: unrelated) { _ in edits += 1 }
    update(false)
    finishEvent(history)
    history.undo()
    precondition(edits == 1 && !history.canUndo)

    history.registerUndo(withTarget: unrelated) { _ in }
    history.setActionName("Edit")
    finishEvent(history)
    update(false)
    update(true)
    finishEvent(history)
    update(false)
    precondition(history.undoActionName == "Edit")
    update(true)
    finishEvent(history)
    review.destroy()
    precondition(history.undoActionName == "Edit")
  }
}
