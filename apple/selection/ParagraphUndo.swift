import UIKit

extension SelectableParagraph {
  // A text view has its own undo manager, and read-only text has nothing to undo.
  override var undoManager: UndoManager? { next?.undoManager }
}
