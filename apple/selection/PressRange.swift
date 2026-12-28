import UIKit

extension SessionView {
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
}
