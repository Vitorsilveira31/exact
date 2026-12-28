import UIKit

/// Buttons with `-exact-menu="selection"` join the selection menu of the field before them.
extension SessionView {
  func textField(
    _ field: UITextField, editMenuForCharactersIn range: NSRange, suggestedActions: [UIMenuElement]
  ) -> UIMenu? {
    fieldMenu(field, [range], suggestedActions)
  }

  @available(iOS 26.0, *)
  func textField(
    _ field: UITextField, editMenuForCharactersInRanges ranges: [NSValue],
    suggestedActions: [UIMenuElement]
  ) -> UIMenu? {
    fieldMenu(field, ranges.map(\.rangeValue), suggestedActions)
  }

  private func fieldMenu(
    _ field: UITextField, _ ranges: [NSRange], _ suggestedActions: [UIMenuElement]
  ) -> UIMenu? {
    let actions = selectionActions(field, ranges)
    return actions.isEmpty ? nil : UIMenu(children: suggestedActions + actions)
  }

  // The parameter is a UITextView so that this overload outranks the stub in EditMenu.swift.
  func selectionActions(_ view: UITextView, _ ranges: [NSRange]) -> [UIMenuElement] {
    (view as? TextInputView).map { selectionActions($0, ranges) } ?? []
  }

  // The app hears one range, so a selection split between text directions offers no action.
  func selectionActions(_ input: TextInputView, _ ranges: [NSRange]) -> [UIMenuElement] {
    guard ranges.count == 1, let range = ranges.first, range.length > 0,
      let id = UInt32(exactly: input.tag), let generation = snapshot?.node(id)?.generation
    else { return [] }
    let source = input.textInputText
    // The field can be edited, recycled or start a composition while the menu is visible.
    let current = { [weak self, weak input] () -> Snapshot? in
      guard let self, let input, self.views[id] === input, input.isFirstResponder,
        input.markedTextRange == nil, !input.textInputIsSecure,
        let scene = self.snapshot, let node = scene.node(id), node.generation == generation,
        !scene.fieldInert(id),
        node.flags & SceneFlag.disabled == 0, self.selects(input, range),
        input.textInputText.utf8.elementsEqual(source.utf8)
      else { return nil }
      return scene
    }
    guard let scene = current() else { return [] }
    return scene.selectionActions(after: id).map { button, flags in
      UIAction(
        title: scene.name(button.node),
        attributes: scene.runs(button) ? [] : .disabled, state: flags & 2 != 0 ? .on : .off
      ) { [weak self] _ in
        guard let self, let scene = current(), scene.runs(button) else { return }
        self.dispatchPress(button.node, generation: button.generation, snapshot: scene)
      }
    }
  }

  /// The app receives the selection of the field that the action follows, also when a person
  /// presses the button in the page.
  func addPressRange(_ button: UInt32, to value: inout String) {
    guard let editor = snapshot?.selectionEditor(before: button),
      let input = views[editor] as? any TextInputView
    else { return }
    let name = selectionName(input)
    guard !name.isEmpty else { return }
    let range = input.textInputSelection ?? NSRange()
    value += " \(range.location) \(NSMaxRange(range))\(name)"
  }

  // A plan with a `TextRange` links the concrete overload.
  @inline(__always) private func selectionName<T>(_: T) -> String { "" }

  /// The enclosing range of a split selection also covers text that is not selected.
  private func selects(_ input: TextInputView, _ range: NSRange) -> Bool {
    if #available(iOS 26.0, *), let view = input as? UITextView {
      return view.selectedRanges == [range]
    }
    return input.textInputSelection == range
  }
}
