import UIKit

/// Presses the pills of texts and fields where a finger finds them.
@MainActor final class AtomPressChecks {
  private weak var host: SessionView?
  private var failures: [String] = []

  init(_ host: SessionView) {
    self.host = host
    wait({ self.controls("plain").count == 1 }) { self.read() }
  }

  private func view(_ name: String) -> UIView {
    host?.views.values.first { $0.accessibilityIdentifier == name } ?? UIView()
  }

  private var said: String { (view("said") as? UILabel)?.text ?? "" }

  private func controls(_ name: String) -> [AtomControl] {
    view(name).layoutIfNeeded()
    return (atomElements(host!, UInt32(clamping: view(name).tag)) ?? []).compactMap {
      $0 as? AtomControl
    }
  }

  private func check(_ holds: Bool, _ claim: String) {
    if !holds { failures.append(claim) }
  }

  /// Presses the control that a finger on this pill reaches, and waits for the app's words.
  private func press(_ name: String, _ index: Int, _ words: String, _ next: @escaping () -> Void) {
    let found = controls(name)
    guard found.indices.contains(index), let window = host?.window else {
      check(false, "\(name) has \(found.count) pills to press")
      return next()
    }
    let control = found[index]
    let center = CGPoint(x: control.bounds.midX, y: control.bounds.midY)
    let hit = window.hitTest(control.convert(center, to: window), with: nil)
    check(
      hit === control, "a finger on pill \(index) of \(name) reaches \(String(describing: hit))")
    control.sendActions(for: .touchUpInside)
    wait({ self.said == words }) {
      self.check(self.said == words, "\(name) \(index) said \(self.said), not \(words)")
      next()
    }
  }

  private func tap(_ name: String) { (view(name) as? UIControl).map { host?.press($0) } }

  private func read() {
    for name in ["read", "select"] {
      let found = controls(name)
      check(
        found.map(\.accessibilityLabel) == ["Sam from work", "guide"],
        "\(name) names \(found.map(\.accessibilityLabel))")
      check(found.map(\.accessibilityTraits) == [.button, .link], "\(name) has other traits")
      check(found.allSatisfy { $0.bounds.width > 20 && $0.bounds.height > 10 }, "\(name) is thin")
    }
    check(controls("quiet").isEmpty, "a text without an action has a pill to press")
    check(controls("late").isEmpty, "an empty text has a pill to press")
    for name in ["cut", "cutselect"] {
      check(controls(name).count == 1, "\(controls(name).count) pills in \(name)")
    }
    let elements = host?.accessibleContent(nil) ?? []
    let read = elements.firstIndex { $0 as? UIView === view("read") }
    let after = read.map { elements[($0 + 1)...].prefix(2).map { $0 is AtomControl } }
    check(after == [true, true], "the pills do not follow their text: \(elements)")
    press("read", 0, "who [Sam](who:1) who:1 3 15 bare") {
      self.press("read", 1, "page [guide](page:a) page:a 20 35 bare") { self.select() }
    }
  }

  private func select() {
    let text = view("select") as? UITextView ?? UITextView()
    text.selectedRange = NSRange(location: 0, length: 2)
    press("select", 0, "who [Sam](who:1) who:1 3 15 bare") {
      self.check(text.selectedRange == NSRange(location: 0, length: 2), "a press selects")
      // The place is one in the part's own text.
      self.press("whole", 0, "who [Kim](who:2) who:2 7 19 bare") {
        // A pill can be all of a text, here and in the field below.
        self.press("only", 0, "who [Sam](who:1) who:1 0 12 bare") {
          self.press("cutselect", 0, "who [Kim](who:2) who:2 3 15 bare") {
            self.press("inrow", 0, "who [Kim](who:2) who:2 9 21 bare") {
              let rowed = (self.view("rowed") as? UILabel)?.text
              self.check(rowed == "0", "a press on a pill presses its row")
              self.scroll()
            }
          }
        }
      }
    }
  }

  /// A row's view shows another row after a scroll.
  private func scroll() {
    press("row0", 0, "who [Sam](who:1) who:1 9 21 bare") {
      let rows = self.view("rows") as? UIScrollView
      rows?.setContentOffset(CGPoint(x: 0, y: 24 * 30), animated: false)
      self.wait({ self.controls("row30").count == 1 }) {
        for index in 28..<34 where self.view("row\(index)").superview != nil {
          let found = self.controls("row\(index)").count
          self.check(found == (index + 1) % 2, "row \(index) has \(found) pills to press")
        }
        self.press("row30", 0, "who [Sam](who:1) who:1 10 22 bare") { self.late() }
      }
    }
  }

  /// Two equal pills stay two, and a text without pills has none to press.
  private func late() {
    tap("toggle")
    wait({ self.controls("late").count == 2 }) {
      self.press("late", 1, "who [Sam](who:1) who:1 12 24 bare") {
        self.tap("toggle")
        self.wait({ self.controls("late").isEmpty }) {
          self.check(self.controls("late").isEmpty, "a pill to press in an empty text")
          self.edit()
        }
      }
    }
  }

  private func edit() {
    let area = view("field") as? UITextView ?? UITextView()
    area.selectedRange = NSRange(location: 2, length: 0)
    press("field", 0, "who [Sam](who:1) who:1 4 16 bare") {
      self.check(!area.isFirstResponder, "a press opens the keyboard")
      self.check(area.selectedRange == NSRange(location: 2, length: 0), "a press moves the caret")
      area.becomeFirstResponder()
      area.selectedRange = NSRange(location: 0, length: 0)
      area.insertText("Please ")
      self.press("field", 0, "who [Sam](who:1) who:1 11 23 bare") {
        self.check(area.isFirstResponder, "a press closes the keyboard")
        self.check(area.selectedRange == NSRange(location: 7, length: 0), "a press after an edit")
        // The last pill is below the field's edge until the text scrolls.
        area.setContentOffset(
          CGPoint(x: 0, y: area.contentSize.height - area.bounds.height), animated: false)
        self.press("field", 1, "who [Kim](who:2) who:2 55 67 bare") { self.plain(area) }
      }
    }
  }

  private func plain(_ area: UITextView) {
    press("plain", 0, "at @ann 0 4 bare") {
      self.tap("begin")
      self.wait({ self.controls("field").count == 1 }) {
        self.press("field", 0, "who [Sam](who:1) who:1 0 12 bare") {
          area.setMarkedText("@", selectedRange: NSRange(location: 1, length: 0))
          self.check(self.controls("field").isEmpty, "a pill to press while a text is composed")
          area.unmarkText()
          area.resignFirstResponder()
          self.tap("begin")
          self.wait({ self.boxes().count == 2 }) { self.tasks(area) }
        }
      }
    }
  }

  private func wait(
    _ ready: @escaping () -> Bool, _ attempts: Int = 80, _ next: @escaping () -> Void
  ) {
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) {
      if attempts == 0 || self.host?.acknowledgement == nil && ready() { return next() }
      self.wait(ready, attempts - 1, next)
    }
  }

  private func finish() {
    let path = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
      .appendingPathComponent("press-atoms.json")
    try! JSONSerialization.data(withJSONObject: ["failures": failures]).write(
      to: path, options: .atomic)
  }
}

extension AtomPressChecks {
  private func boxes() -> [UIButton] {
    view("field").layoutIfNeeded()
    return (host?.accessibleContent(nil) ?? []).compactMap { $0 as? UIButton }
      .filter { $0.superview === view("field") }.sorted { $0.frame.minY < $1.frame.minY }
  }

  private func tasks(_ area: UITextView) {
    guard let first = boxes().first, boxes().count == 2, let window = area.window else {
      check(false, "missing task checkboxes")
      return finish()
    }
    let original =
      "- [ ] Send the notes to everyone who came to the meeting\n- [X] Book **the** [rooms](who:1)\ncontinuation"
    let checked = original.replacingOccurrences(of: "[ ]", with: "[x]")
    let range = (original as NSString).range(of: "Book")
    area.selectedRange = range
    check(first.frame.height >= 24 && first.currentImage != nil, "missing or small box")
    check(
      first.accessibilityLabel == "Send the notes to everyone who came to the meeting"
        && !first.isSelected && boxes()[1].isSelected,
      "task label or state")
    check(first.frame.maxY <= boxes()[1].frame.minY, "overlap \(first.frame), \(boxes()[1].frame)")
    check(
      boxes()[1].accessibilityLabel == "Book the rooms",
      "task label includes markup or continuation")
    // Reapply the atom faces and let TextKit cache the new colour before the next layout.
    (area as? AtomTextArea)?.applyAtoms()
    area.textColor = .red
    let layout = area.textLayoutManager!
    _ = layout.textLayoutFragment(for: layout.documentRange.location)
    area.setNeedsLayout()
    area.layoutIfNeeded()
    let line =
      layout.textLayoutFragment(for: layout.documentRange.location)?.textElement as? NSTextParagraph
    let color =
      line?.attributedString.attribute(.foregroundColor, at: 0, effectiveRange: nil) as? UIColor
    check(color == .clear, "task source visible \(String(describing: line?.attributedString))")
    if #available(iOS 17, *) {
      check(first.accessibilityTraits.contains(.toggleButton), "missing toggle trait")
    }
    // Selecting the second task can scroll the first line out of this short field.
    area.setContentOffset(.zero, animated: false)
    area.layoutIfNeeded()
    let word = area.caretRect(for: area.position(from: area.beginningOfDocument, offset: 6)!)
    func hit(_ x: CGFloat) -> UIView? {
      window.hitTest(area.convert(CGPoint(x: x, y: word.midY), to: window), with: nil)
    }
    let end = (original as NSString).range(of: "meeting").location
    let last = area.caretRect(for: area.position(from: area.beginningOfDocument, offset: end)!)
    check(last.minY > word.minY && first.frame.maxY <= last.midY, "box covers a wrapped line")
    check(
      hit(word.minX - 2) === first, "gutter at \(word) misses \(first.frame), field \(area.bounds)")
    let target = hit(word.minX + 4)
    check(
      target === area || target?.isDescendant(of: area) == true && target !== first,
      "box covers words")
    func ticked() -> Bool {
      area.text == checked && area.selectedRange == range && !area.isFirstResponder
    }
    // Seed the original fault by sending the touch to a box with no target.
    let actions = first.actions(forTarget: first, forControlEvent: .touchUpInside) ?? []
    first.removeTarget(first, action: nil, for: .touchUpInside)
    first.sendActions(for: .touchUpInside)
    for action in actions {
      first.addTarget(first, action: NSSelectorFromString(action), for: .touchUpInside)
    }
    check(!ticked(), "accepted a disconnected checkbox")
    area.isEditable = false
    first.sendActions(for: .touchUpInside)
    check(area.text == original, "read-only task changed")
    area.isEditable = true
    first.sendActions(for: .touchUpInside)
    check(ticked(), "press lost focus, selection or source")
    func delivered(_ count: Int, _ value: String) -> Bool {
      self.said == "\(count) " + value.replacingOccurrences(of: "\n", with: " ")
    }
    wait({ delivered(1, checked) && self.boxes().first?.isSelected == true }) {
      self.check(
        delivered(1, checked) && first.accessibilityValue == "Checked",
        "one task input: \(self.said)")
      area.becomeFirstResponder()
      area.undoManager?.undo()
      self.wait({ delivered(2, original) }) {
        self.check(
          delivered(2, original) && area.text == original && area.selectedRange == range,
          "one task undo")
        guard let second = self.boxes().last else {
          self.check(false, "lost box on undo")
          return self.finish()
        }
        let off = original.replacingOccurrences(of: "[X]", with: "[ ]")
        self.check(second.accessibilityActivate(), "VoiceOver press")
        self.wait({ delivered(3, off) }) {
          self.check(
            delivered(3, off) && area.text == off && area.selectedRange == range
              && area.isFirstResponder,
            "focused task press")
          let history = area.undoManager
          area.isEditable = false
          self.check(history?.canUndo == true, "task missing from Undo")
          history?.undo()
          self.check(area.text == off, "Undo changed a read-only task")
          area.isEditable = true
          area.becomeFirstResponder()
          self.compose(area)
        }
      }
    }
  }

  private func compose(_ area: UITextView) {
    let position = (area.text as NSString).range(of: "Send").location
    area.selectedRange = NSRange(location: position, length: 0)
    area.setMarkedText("字", selectedRange: NSRange(location: 1, length: 0))
    let source = area.text!
    wait({
      self.boxes().first?.accessibilityLabel
        == "字Send the notes to everyone who came to the meeting"
    }) {
      self.check(area.markedTextRange != nil, "composition ended before the press")
      let selection = area.selectedRange
      self.boxes().last?.sendActions(for: .touchUpInside)
      let expected = source.replacingOccurrences(of: "[ ] Book", with: "[x] Book")
      self.check(
        area.text == expected && area.markedTextRange.flatMap { area.text(in: $0) } == "字",
        "press on \(source.debugDescription) made \(area.text.debugDescription), mark \(String(describing: area.markedTextRange))"
      )
      self.check(area.selectedRange == selection, "press moved the caret in the marked word")
      self.wait({ self.boxes().last?.isSelected == true }) {
        area.insertText("文字")
        self.check(
          area.text == expected.replacingOccurrences(of: "字", with: "文字"), "lost candidate")
        self.wait({ area.markedTextRange == nil }) {
          self.undoAfterCommit(area, position)
        }
      }
    }
  }

  private func undoAfterCommit(_ area: UITextView, _ position: Int) {
    let committed = area.text!
    let original = committed.replacingOccurrences(of: "文字", with: "")
    let history = area.undoManager
    history?.undo()
    check(area.text == original, "Undo should remove the committed word")
    history?.undo()
    check(
      area.text == original.replacingOccurrences(of: "[x] Book", with: "[ ] Book"),
      "Undo missed the task after composition: \(area.text!)")
    history?.redo()
    history?.redo()
    check(area.text == committed, "Redo lost the word or the task")
    area.selectedRange = NSRange(location: position, length: 2)
    area.setMarkedText("文字", selectedRange: NSRange(location: 2, length: 0))
    wait({ self.boxes().last?.isSelected == true }) {
      // UIKit can keep the marked word while the selection moves outside it.
      let before = NSRange(location: 0, length: 0)
      area.selectedRange = before
      self.check(area.markedTextRange != nil, "moving the caret ended composition")
      self.check(self.boxes().last?.accessibilityActivate() == true, "press before commit")
      self.check(
        area.selectedRange == before
          && area.markedTextRange.flatMap { area.text(in: $0) } == "文字",
        "press moved the caret or lost the marked word")
      area.unmarkText()
      area.resignFirstResponder()
      self.recycle(area)
    }
  }

  private func recycle(_ area: UITextView) {
    let content = area.textLayoutManager?.textContentManager as? NSTextContentStorage
    let controls = boxes()
    check(!controls.isEmpty && content?.delegate === area, "missing tasks before recycling")
    host?.resetRecycledInput(UInt32(area.tag), area)
    check(controls.allSatisfy { $0.superview == nil }, "recycled editor kept a task button")
    check(content?.delegate !== area, "recycled editor kept the task delegate")
    finish()
  }
}
