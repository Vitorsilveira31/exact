import ExactAppModules
import UIKit

import enum ExactModules.ModuleCallError

final class ReadingEditorModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Editor.tag: Editor.factory { _, events in Editor(events: events) }]
  }
}

private final class Editor: LocalReadingEditor_ReadingEditor {
  private let field = ReadingView()
  override var view: UIView { field }

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    field.changed = { [weak self] document in try? self?.emitChanged(document) }
    field.prepare()
  }

  override func update(_ props: Props) throws {
    try field.receive(props.document)
  }

  override func destroy() {
    field.changed = nil
    field.delegate = nil
    field.textStorage.delegate = nil
    field.resignFirstResponder()
    field.undoManager?.removeAllActions()
  }
}

private final class ReadingView: UITextView, UITextViewDelegate, NSTextStorageDelegate {
  var changed: ((ReadingDocument) -> Void)?
  private var document: ReadingDocument?
  private var untouched: (prefix: Int, suffix: Int)?
  private var base: [NSAttributedString.Key: Any] = [:]
  private var deferred: ReadingDocument?
  private let history = UndoManager()
  override var undoManager: UndoManager? { history }

  func prepare() {
    delegate = self
    textStorage.delegate = self
    if #available(iOS 17, *) {
      registerForTraitChanges([UITraitPreferredContentSizeCategory.self]) {
        (field: ReadingView, _: UITraitCollection) in field.updateStyle()
      }
    }
    // UIKit's text-only registrations would split a conversion across undo steps.
    history.groupsByEvent = false
  }

  func receive(_ next: ReadingDocument) throws {
    if let current = deferred ?? document, next.revision <= current.revision { return }
    guard next.isValid else {
      throw ModuleCallError.invalidArgument(
        field: "document",
        detail:
          "Use an integer revision and ordered, nonoverlapping readings on whole characters in UTF-16 offsets."
      )
    }
    if markedTextRange != nil {
      deferred = next
      return
    }
    reset(next)
  }

  private func reset(_ next: ReadingDocument) {
    history.removeAllActions()
    if history.isUndoRegistrationEnabled { history.disableUndoRegistration() }
    display(next, selection: selectedRange)
  }

  @available(iOS, deprecated: 17)
  override func traitCollectionDidChange(_ previous: UITraitCollection?) {
    super.traitCollectionDidChange(previous)
    if #unavailable(iOS 17),
      previous?.preferredContentSizeCategory != traitCollection.preferredContentSizeCategory
    {
      updateStyle()
    }
  }

  private func updateStyle(replacingText text: String? = nil) {
    let font = UIFont.preferredFont(forTextStyle: .body, compatibleWith: traitCollection)
    let style = NSMutableParagraphStyle()
    style.lineSpacing = ceil(font.pointSize / 2)
    textContainerInset.top = 8 + style.lineSpacing
    base = [
      .font: font, .paragraphStyle: style, .foregroundColor: UIColor.label,
    ]
    if let text {
      textStorage.setAttributedString(NSAttributedString(string: text, attributes: base))
    } else {
      textStorage.addAttributes(base, range: NSRange(0..<textStorage.length))
    }
    typingAttributes = base
  }

  private func display(_ next: ReadingDocument, selection: NSRange) {
    untouched = nil
    deferred = nil
    textStorage.delegate = nil
    if markedTextRange != nil { super.unmarkText() }
    if document == nil || !textStorage.string.utf16.elementsEqual(next.text.utf16) {
      updateStyle(replacingText: next.text)
    }
    let length = textStorage.length
    selectedRange = NSMaxRange(selection) <= length ? selection : NSRange(length..<length)
    document = next
    next.annotate(textStorage)
    textStorage.delegate = self
  }

  // insertText and marked text can bypass shouldChangeTextIn. Distances from
  // the two ends survive length changes as a conversion expands in either direction.
  nonisolated func textStorage(
    _ textStorage: NSTextStorage, willProcessEditing mask: NSTextStorage.EditActions,
    range: NSRange, changeInLength delta: Int
  ) {
    guard mask.contains(.editedCharacters) else { return }
    let prefix = range.location
    let suffix = textStorage.length - NSMaxRange(range)
    MainActor.assumeIsolated {
      untouched = (
        min(untouched?.prefix ?? prefix, prefix), min(untouched?.suffix ?? suffix, suffix)
      )
    }
  }

  func textViewDidChange(_ textView: UITextView) {
    commit()
  }

  override func unmarkText() {
    super.unmarkText()
    commit()
  }

  private func commit() {
    guard markedTextRange == nil, let before = document else { return }
    if let incoming = deferred {
      reset(incoming)
      return
    }
    guard let (prefix, suffix) = untouched else { return }
    untouched = nil
    let range = NSRange(prefix..<(before.text.utf16.count - suffix))
    if range.length == 0 && textStorage.string.utf16.elementsEqual(before.text.utf16) { return }
    let next = before.applying(range, text: textStorage.string)
    remember(before, selection: range)
    document = next
    textStorage.setAttributes(base, range: NSRange(prefix..<(textStorage.length - suffix)))
    next.annotate(textStorage)
    changed?(next)
  }

  private func remember(_ previous: ReadingDocument, selection: NSRange) {
    if !history.isUndoRegistrationEnabled { history.enableUndoRegistration() }
    history.beginUndoGrouping()
    history.registerUndo(withTarget: self) { field in
      guard let current = field.document else { return }
      field.remember(current, selection: field.selectedRange)
      let restored = ReadingDocument(
        text: previous.text, readings: previous.readings,
        revision: (field.deferred ?? current).revision + 1)
      field.display(restored, selection: selection)
      field.changed?(restored)
    }
    history.endUndoGrouping()
    history.disableUndoRegistration()
  }
}
