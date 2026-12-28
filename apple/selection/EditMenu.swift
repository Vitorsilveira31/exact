import UIKit

/// Adds Markdown formats and app actions after the system's own commands.
extension SessionView {
  func textView(
    _ view: UITextView, editMenuForTextIn range: NSRange, suggestedActions: [UIMenuElement]
  ) -> UIMenu? {
    editMenu(view, [range], suggestedActions)
  }

  // Text of both directions can give one drag several ranges.
  @available(iOS 26.0, *)
  func textView(
    _ view: UITextView, editMenuForTextInRanges ranges: [NSValue], suggestedActions: [UIMenuElement]
  ) -> UIMenu? {
    editMenu(view, ranges.map(\.rangeValue), suggestedActions)
  }

  private func editMenu(
    _ view: UITextView, _ ranges: [NSRange], _ suggestedActions: [UIMenuElement]
  ) -> UIMenu? {
    let added = markdownMenus(view, ranges) + selectionActions(view, ranges)
    return added.isEmpty ? nil : UIMenu(children: suggestedActions + added)
  }

  // MarkdownMenu.swift and SelectionActions.swift take these over for a plan that selects them.
  @inline(__always) private func markdownMenus<T>(_: T, _: [NSRange]) -> [UIMenuElement] { [] }
  @inline(__always) private func selectionActions<T>(_: T, _: [NSRange]) -> [UIMenuElement] { [] }
}
