import UIKit

extension ParagraphSelection {
  func textView(
    _ view: UITextView, editMenuForTextIn range: NSRange, suggestedActions: [UIMenuElement]
  ) -> UIMenu? {
    menu(view, [range], suggestedActions)
  }

  @available(iOS 26.0, *)
  func textView(
    _ view: UITextView, editMenuForTextInRanges ranges: [NSValue], suggestedActions: [UIMenuElement]
  ) -> UIMenu? {
    menu(view, ranges.map(\.rangeValue), suggestedActions)
  }

  private func menu(_ view: UITextView, _ ranges: [NSRange], _ system: [UIMenuElement]) -> UIMenu? {
    guard view.isFirstResponder, ranges == [view.selectedRange] else { return nil }
    let actions = commands(view).map { name, run in
      UIAction(title: name) { [weak view] _ in
        if view?.isFirstResponder == true { _ = run() }
      }
    }
    return actions.isEmpty ? nil : UIMenu(children: system + actions)
  }

  private func current(_ view: UITextView, _ range: NSRange) -> Snapshot? {
    guard range.length > 0, view.selectedRange == range, view.delegate === self,
      delivered(range), let host, host.views[id] === view, let scene = host.snapshot,
      let node = scene.node(id), node.generation == generation,
      node.flags & SceneFlag.disabled == 0, !scene.inert(id),
      matches(view, scene)
    else { return nil }
    if #available(iOS 26.0, *), view.selectedRanges != [range] { return nil }
    return scene
  }

  fileprivate func commands(_ view: UITextView) -> [(String, () -> Bool)] {
    let range = view.selectedRange
    guard let scene = current(view, range) else { return [] }
    let version = selectionVersion
    return scene.selectionActions(after: id).compactMap { button, _ in
      guard scene.runs(button) else { return nil }
      let name = scene.name(button.node)
      return (
        name,
        { [weak self, weak view] in
          guard let self, let view, let host, selectionVersion == version,
            let live = current(view, range),
            live.runs(button), live.name(button.node) == name,
            live.selectionActions(after: id).contains(where: { $0.button.node == button.node })
          else { return false }
          host.dispatchPress(button.node, generation: button.generation, snapshot: live)
          return true
        }
      )
    }
  }
}

extension SelectableParagraph {
  override var accessibilityCustomActions: [UIAccessibilityCustomAction]? {
    get {
      let existing = super.accessibilityCustomActions
      guard #available(iOS 18.0, *), let selection = delegate as? ParagraphSelection else {
        return existing
      }
      let commands = selection.commands(self)
      guard !commands.isEmpty else { return existing }
      return (existing ?? [])
        + commands.map { name, run in
          let action = UIAccessibilityCustomAction(name: name) { _ in run() }
          action.category = UIAccessibilityCustomAction.editCategory
          return action
        }
    }
    set { super.accessibilityCustomActions = newValue }
  }
}
