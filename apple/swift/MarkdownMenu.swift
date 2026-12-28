import UIKit

extension SessionView {
  /// `line` holds a command, a newline and its argument. Nil leaves the focus where it is.
  func markdownFormat(_ field: any TextInputView, _ line: String) -> (() -> Void)? {
    let words = line.split(separator: "\n", maxSplits: 1, omittingEmptySubsequences: false)
    guard let area = field as? MarkdownTextArea, area.markdownMode != 0, words.count == 2
    else { return nil }
    let (command, argument) = (String(words[0]), String(words[1]))
    // A block moves only in the editor that already has the focus.
    if argument.isEmpty, let move = area.moveBlock(command) {
      return area.isFirstResponder ? move : nil
    }
    guard area.change(command, argument) != nil else { return nil }
    return { _ = area.applyMarkdown(command, argument) }
  }

  func markdownMenus(_ view: UITextView, _ ranges: [NSRange]) -> [UIMenuElement] {
    guard let area = view as? MarkdownTextArea, let id = UInt32(exactly: area.tag),
      area.textInputHost === self, area.markdownMode != 0,
      let generation = snapshot?.node(id)?.generation, area.ranges == ranges,
      let source = area.text
    else { return [] }
    let current = { [weak self, weak area] () -> MarkdownTextArea? in
      // The field can be recycled or changed while the menu is visible.
      guard let self, let area, area.textInputHost === self, area.editMode != 0,
        area.tag == Int(id), self.snapshot?.node(id)?.generation == generation,
        area.ranges == ranges, area.text?.utf8.elementsEqual(source.utf8) == true
      else { return nil }
      return area
    }
    let selects = ranges.contains { $0.length > 0 }
    let items = (selects ? markdownFormats(source, ranges) : []).map { title, command, checked in
      UIAction(title: title, state: checked ? .on : .off) { _ in
        _ = current()?.applyMarkdown(command)
      }
    }
    return (items.isEmpty ? [] : [UIMenu(title: "Format", children: items)])
      + blockMenu(area, current)
  }

  // BlockMoves.swift takes this over for a plan that moves blocks.
  @inline(__always) private func blockMenu<T>(_: T, _: () -> T?) -> [UIMenu] { [] }
}

// FieldLength.swift takes this over for a plan with `maxlength`.
@inline(__always) private func fieldLimit<T>(_: T) -> Int? { nil }

final class MarkdownTextArea: MarkdownTextAreaBase, MarkdownTaskEditor, NSTextContentStorageDelegate
{
  private var tasks: [MarkdownTask] = []
  private var prefixes: [Int: Int] = [:]
  private weak var backing: NSTextContentStorageDelegate?
  private var reading = false
  private var showsTasks = false

  override init(frame: CGRect, textContainer: NSTextContainer?) {
    super.init(frame: frame, textContainer: textContainer)
    NotificationCenter.default.addObserver(
      self, selector: #selector(sourceChanged), name: NSTextStorage.didProcessEditingNotification,
      object: textStorage)
  }

  required init?(coder: NSCoder) { nil }

  override func textInputApplyStyle(
    font: UIFont, adjustsFont: Bool, color: UIColor, alignment: NSTextAlignment?
  ) {
    super.textInputApplyStyle(
      font: font, adjustsFont: adjustsFont, color: color, alignment: alignment)
    let enabled = (fieldHints?.markdown ?? 0) != 0
    guard enabled != showsTasks else { return }
    if enabled {
      showsTasks = true
      readTasks()
    } else {
      hideTasks()
    }
  }

  override func textInputResetRecycled() {
    hideTasks()
    undoManager?.removeAllActions(withTarget: self)
    super.textInputResetRecycled()
  }

  private func hideTasks() {
    showsTasks = false
    present([])
    for box in boxes { box.removeFromSuperview() }
    backing = nil
  }

  @objc private func sourceChanged() {
    if showsTasks && textStorage.editedMask.contains(.editedCharacters) { readTasks() }
  }

  // Keep at most one parse in flight. The input method can change the offsets of later tasks.
  private func readTasks() {
    guard !reading else { return }
    reading = true
    Task { @MainActor [weak self] in
      guard let self else { return }
      defer { reading = false }
      while showsTasks {
        let source = textStorage.string
        let found = await Task.detached(priority: .userInitiated) { () -> [MarkdownTask] in
          guard source.utf8.contains(UInt8(ascii: "[")), let result = runMarkdown(source, []),
            let paragraphs = result["p"] as? [[Int]], let content = result["content"] as? [Int],
            let hidden = result["h"] as? [[Int]], let spans = result["s"] as? [[Any]]
          else { return [] }
          return MarkdownTask.read(source, paragraphs, content, hidden, spans)
        }.value
        guard showsTasks, source.utf8.elementsEqual(textStorage.string.utf8) else { continue }
        present(found)
        return
      }
    }
  }

  private func present(_ found: [MarkdownTask]) {
    guard !tasks.isEmpty || !found.isEmpty else { return }
    guard tasks != found else { return setNeedsLayout() }
    tasks = found
    prefixes = Dictionary(
      uniqueKeysWithValues: found.map { ($0.prefix.location, $0.prefix.length) })
    installParagraphs(tasksChanged: true)
    setNeedsLayout()
  }

  // A field can already have a delegate that draws pills. Style its layout copy
  // so typing, copying and composition always use the original source.
  private func installParagraphs(tasksChanged: Bool = false) {
    guard let content = textLayoutManager?.textContentManager as? NSTextContentStorage else {
      return
    }
    if tasks.isEmpty {
      if content.delegate === self { content.delegate = backing }
    } else if content.delegate !== self {
      backing = content.delegate
      content.delegate = self
    } else if !tasksChanged {
      return
    }
    // TextKit may have cached a paragraph while the pill delegate was installed.
    textStorage.edited(.editedAttributes, range: NSRange(0..<textStorage.length), changeInLength: 0)
  }

  func textContentStorage(_ content: NSTextContentStorage, textParagraphWith range: NSRange)
    -> NSTextParagraph?
  {
    let prior = backing?.textContentStorage?(content, textParagraphWith: range)
    guard let length = prefixes[range.location], length <= range.length else { return prior }
    let text = prior?.attributedString ?? textStorage.attributedSubstring(from: range)
    let shown = NSMutableAttributedString(attributedString: text)
    let marker = NSRange(location: 0, length: length)
    let base = shown.attribute(.paragraphStyle, at: 0, effectiveRange: nil) as? NSParagraphStyle
    let style = (base ?? .default).mutableCopy() as! NSMutableParagraphStyle
    style.fitTask(shown.attributedSubstring(from: marker))
    shown.addAttribute(.paragraphStyle, value: style, range: NSRange(0..<shown.length))
    shown.addAttribute(.foregroundColor, value: UIColor.clear, range: marker)
    return NSTextParagraph(attributedString: shown)
  }

  override var isEditable: Bool { didSet { setNeedsLayout() } }

  fileprivate var boxes: [TaskButton] { subviews.compactMap { $0 as? TaskButton } }

  override func layoutSubviews() {
    if !tasks.isEmpty { installParagraphs() }
    super.layoutSubviews()
    guard !tasks.isEmpty || !boxes.isEmpty, let layout = textLayoutManager else { return }
    let origin = CGPoint(x: textContainerInset.left, y: textContainerInset.top)
    var held = boxes[...]
    for task in tasks {
      guard let frame = task.frame(layout, origin, textContainer.size.width) else { continue }
      let box = held.popFirst() ?? TaskButton(frame: frame)
      if box.frame != frame { box.frame = frame }
      if box.task != task {
        box.task = task
        box.isSelected = task.checked
        box.accessibilityLabel = task.label
        box.accessibilityValue = task.checked ? "Checked" : "Unchecked"
      }
      box.isEnabled = isEditable
      if box.superview == nil { addSubview(box) }
    }
    for box in held { box.removeFromSuperview() }
  }

  override func touchesShouldCancel(in view: UIView) -> Bool {
    view is TaskButton || super.touchesShouldCancel(in: view)
  }

  @discardableResult fileprivate func tick(_ task: MarkdownTask) -> Bool {
    guard let edit = task.toggle(textStorage) else { return false }
    return editMark(edit.span, edit.text.string)
  }

  private var candidateRange: NSRange? {
    guard let mark = markedTextRange else { return nil }
    return NSRange(
      location: offset(from: beginningOfDocument, to: mark.start),
      length: offset(from: mark.start, to: mark.end))
  }

  func replaceMark(_ range: NSRange, with value: String) {
    _ = editMark(range, value)
  }

  // Undo and Redo must ask the current field for permission too.
  private func editMark(_ range: NSRange, _ value: String) -> Bool {
    guard isEditable, showsTasks, let host = textInputHost, host.textInputPermitsEdit(self),
      NSMaxRange(range) <= textStorage.length,
      textStorage.length <= (fieldLimit(fieldHints) ?? Int.max),
      host.textView(self, shouldChangeTextIn: range, replacementText: value)
    else { return false }
    if let marked = candidateRange {
      guard NSIntersectionRange(marked, range).length == 0 else { return false }
      // A storage edit can clear the candidate even in another paragraph.
      let word = (textStorage.string as NSString).substring(with: marked)
      let selection = selectedRange
      delegate = nil
      changeMark(textStorage, undoManager, range, value, marked: marked)
      if markedTextRange == nil {
        undoManager?.disableUndoRegistration()
        selectedRange = marked
        let inside = NSIntersectionRange(selection, marked)
        let offset = min(marked.length, max(0, selection.location - marked.location))
        setMarkedText(word, selectedRange: NSRange(location: offset, length: inside.length))
        undoManager?.enableUndoRegistration()
      }
      if selectedRange != selection { selectedRange = selection }
      delegate = host
    } else {
      changeMark(textStorage, undoManager, range, value)
    }
    host.textInputDidEdit(self)
    return true
  }

  // BlockMoves.swift takes this over for a plan that moves blocks.
  @inline(__always) fileprivate func moveBlock<T>(_: T) -> (() -> Void)? { nil }

  private var fieldHints: ExactSceneFieldHints? {
    UInt32(exactly: tag).flatMap { textInputHost?.snapshot?.row($0, .fieldhints) }
  }

  // The enclosing range of a split selection also covers text that is not selected.
  var ranges: [NSRange] {
    get {
      if #available(iOS 26.0, *) { return selectedRanges }
      return [selectedRange]
    }
    set {
      if #available(iOS 26.0, *) {
        selectedRanges = newValue
      } else if let range = newValue.first {
        selectedRange = range
      }
    }
  }

  fileprivate var markdownMode: UInt32 {
    guard isEditable, markedTextRange == nil, let host = textInputHost,
      host.textInputPermitsEdit(self), let row = fieldHints
    else { return 0 }
    return row.markdown
  }

  var editMode: UInt32 { isFirstResponder ? markdownMode : 0 }

  // Return replaces one range.
  private var activeMode: UInt32 { ranges.count == 1 ? editMode & 3 : 0 }

  // In Markdown both are off unless the app turns them on (`field_hints` in core-plan).
  override func becomeFirstResponder() -> Bool {
    let off = fieldHints?.substitutions_off ?? 0
    smartQuotesType = off & 1 == 0 ? .default : .no
    smartDashesType = off & 2 == 0 ? .default : .no
    return super.becomeFirstResponder()
  }

  override var keyCommands: [UIKeyCommand]? {
    guard activeMode == 2 else { return super.keyCommands }
    let line = UIKeyCommand(input: "\r", modifierFlags: .shift, action: #selector(softReturn))
    line.wantsPriorityOverSystemBehavior = true
    return (super.keyCommands ?? []) + [line]
  }

  @objc private func softReturn() {
    guard activeMode == 2, !applyMarkdown("newline"),
      // UIKit does not ask about a line that a command inserts.
      delegate?.textView?(self, shouldChangeTextIn: selectedRange, replacementText: "\n") != false
    else { return }
    super.insertText("\n")
  }

  override func insertText(_ text: String) {
    let mode = text == "\n" ? activeMode : 0
    if mode != 0 && applyMarkdown(mode == 2 ? "paragraph" : "newline") { return }
    super.insertText(text)
  }

  // UIKit owns plain newlines.
  fileprivate func applyMarkdown(_ command: String, _ argument: String? = nil) -> Bool {
    change(command, argument).map(apply) ?? false
  }

  /// Nil if the command changes nothing here.
  fileprivate func change(_ command: String, _ argument: String?) -> MarkdownEdit? {
    markdownEdit(textStorage, ranges, command, argument).flatMap { fits($0) ? $0 : nil }
  }

  // Cutting an edit to maxlength could leave half a marker.
  func fits(_ edit: MarkdownEdit) -> Bool {
    guard let limit = fieldLimit(fieldHints) else { return true }
    return textStorage.length - edit.span.length + edit.text.length <= limit
  }

  // One replacement gives list renumbering a single Undo step.
  func apply(_ edit: MarkdownEdit) -> Bool {
    // An edit that the field refuses must not leave an undo step.
    guard
      delegate?.textView?(
        self, shouldChangeTextIn: edit.span, replacementText: edit.text.string) != false
    else { return false }
    func select(_ area: MarkdownTextArea, _ ranges: [NSRange]) { area.ranges = ranges }
    undoMarkdown(undoManager, self, ranges, edit.selections, select) {
      selectedRange = edit.span
      if edit.text.length == 0 {
        deleteBackward()
      } else {
        super.insertText(edit.text.string)
      }
    }
    ranges = edit.selections
    return true
  }
}

private final class TaskButton: UIButton {
  var task: MarkdownTask?
  override init(frame: CGRect) {
    super.init(frame: frame)
    setImage(UIImage(systemName: "square"), for: .normal)
    setImage(UIImage(systemName: "checkmark.square.fill"), for: .selected)
    if #available(iOS 17, *) {
      accessibilityTraits.insert(.toggleButton)
    } else {
      accessibilityHint = "Checkbox"
    }
    addTarget(self, action: #selector(tick), for: .touchUpInside)
  }

  required init?(coder: NSCoder) { nil }

  @objc private func tick() {
    if let task { (superview as? MarkdownTextArea)?.tick(task) }
  }

  override func accessibilityActivate() -> Bool {
    guard isEnabled, let task, let area = superview as? MarkdownTextArea else { return false }
    return area.tick(task)
  }
}

@MainActor func taskElements(_ host: SessionView, _ id: UInt32) -> [Any]? {
  guard let area = host.views[id] as? MarkdownTextArea else { return nil }
  let boxes = area.boxes
  return boxes.isEmpty ? nil : boxes
}

@MainActor func withTaskBoxes(_ content: [Any]) -> [Any] {
  content.flatMap { element -> [Any] in
    guard let area = element as? MarkdownTextArea else { return [element] }
    return [element] + area.boxes
  }
}
