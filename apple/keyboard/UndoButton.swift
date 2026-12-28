// Linked for a button whose `aria-keyshortcuts` names Command-Z, with or without Shift.
// The iPad menu bar sends `undo:` and `redo:` for these keys. For Shake to Undo, UIKit shows an
// alert for the undo manager of the first responder.
private final class UndoButtons: UndoManager {
  static let key = unsafeBitCast(UndoButtons.self, to: UnsafeRawPointer.self)
  weak var screen: ScreenController?
  private(set) var shaking = false
  private var responder: ShakeResponder?

  private func button(_ flags: UIKeyModifierFlags) -> UIKeyCommand? {
    guard let screen else { return nil }
    return ScreenController.shortcuts([screen]).first {
      $0.input == "z" && $0.modifierFlags == flags && screen.resolve($0, name: true) != nil
    }
  }
  private var undoButton: UIKeyCommand? { button(.command) }
  private var redoButton: UIKeyCommand? { button([.command, .shift]) }

  override var canUndo: Bool { undoButton != nil }
  override var canRedo: Bool { redoButton != nil }
  override var undoMenuItemTitle: String { undoButton?.title ?? super.undoMenuItemTitle }
  override var redoMenuItemTitle: String { redoButton?.title ?? super.redoMenuItemTitle }
  override func undo() { undoButton.map { screen?.activateShortcut($0) } }
  override func redo() { redoButton.map { screen?.activateShortcut($0) } }

  // A page has no first responder until a person edits or selects something. A fullscreen route
  // takes the screen's own view out of the window.
  @MainActor func beginShake(in window: UIWindow) {
    endShake()
    shaking = canUndo || canRedo
    guard shaking, !holdsFirstResponder(window) else { return }
    let view = ShakeResponder()
    view.buttons = self
    window.addSubview(view)
    view.becomeFirstResponder()
    responder = view
  }

  @MainActor func endShake() {
    shaking = false
    responder?.removeFromSuperview()
    responder = nil
  }
}

private final class ShakeResponder: UIView {
  weak var buttons: UndoButtons?
  override var canBecomeFirstResponder: Bool { true }
  override var undoManager: UndoManager? { buttons }

  override func motionEnded(_ motion: UIEvent.EventSubtype, with event: UIEvent?) {
    super.motionEnded(motion, with: event)
    buttons?.endShake()
  }

  override func motionCancelled(_ motion: UIEvent.EventSubtype, with event: UIEvent?) {
    super.motionCancelled(motion, with: event)
    buttons?.endShake()
  }
}

extension ScreenController {
  // A text field keeps its own undo. A focused canvas and a text selection have none.
  fileprivate var undoButtons: UndoButtons? {
    guard let host = soleSession else { return nil }
    let editor = shortcutEditor(host)
    return editor is UITextField || (editor as? UITextView)?.isEditable == true ? nil : pageUndo
  }

  private var pageUndo: UndoButtons {
    if let buttons = objc_getAssociatedObject(self, UndoButtons.key) as? UndoButtons {
      return buttons
    }
    let buttons = UndoButtons()
    buttons.screen = self
    objc_setAssociatedObject(self, UndoButtons.key, buttons, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return buttons
  }

  @objc fileprivate func undo(_: Any?) { undoButtons?.undo() }
  @objc fileprivate func redo(_: Any?) { undoButtons?.redo() }

  override func canPerformAction(_ action: Selector, withSender sender: Any?) -> Bool {
    switch action {
    case #selector(undo(_:)): return undoButtons?.canUndo == true
    case #selector(redo(_:)): return undoButtons?.canRedo == true
    default: return super.canPerformAction(action, withSender: sender)
    }
  }

  // VoiceOver offers Undo on every element below a responder with an undo manager, so the screen
  // has this one only during a shake.
  override var undoManager: UndoManager? {
    guard let buttons = undoButtons, buttons.shaking else { return super.undoManager }
    return buttons
  }

  override func motionBegan(_ motion: UIEvent.EventSubtype, with event: UIEvent?) {
    if motion == .motionShake, let window = shortcutWindow { undoButtons?.beginShake(in: window) }
    super.motionBegan(motion, with: event)
  }

  override func motionEnded(_ motion: UIEvent.EventSubtype, with event: UIEvent?) {
    super.motionEnded(motion, with: event)
    pageUndo.endShake()
  }

  override func motionCancelled(_ motion: UIEvent.EventSubtype, with event: UIEvent?) {
    super.motionCancelled(motion, with: event)
    pageUndo.endShake()
  }
}

@MainActor private func holdsFirstResponder(_ view: UIView) -> Bool {
  view.isFirstResponder || view.subviews.contains(where: holdsFirstResponder)
}

@MainActor private func titleUndo(_ screen: ScreenController, _ command: UICommand) {
  guard let buttons = screen.undoButtons else { return }
  if command.action == #selector(ScreenController.undo(_:)), buttons.canUndo {
    command.title = buttons.undoMenuItemTitle
  } else if command.action == #selector(ScreenController.redo(_:)), buttons.canRedo {
    command.title = buttons.redoMenuItemTitle
  }
}
