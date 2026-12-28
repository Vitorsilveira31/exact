import UIKit

@MainActor func syncKeyboardAccessory(_ area: SceneTextArea, reset: Bool) -> Bool {
  let hints: ExactSceneFieldHints? =
    reset ? nil : area.textInputHost?.snapshot?.row(UInt32(clamping: area.tag), .fieldhints)
  guard (hints?.editor_events ?? 0) & 16 != 0, area.inputView == nil else {
    guard area.inputAccessoryView != nil else { return false }
    area.inputAccessoryView = nil
    return true
  }
  if let toolbar = area.inputAccessoryView {
    if toolbar.tintColor != area.tintColor { toolbar.tintColor = area.tintColor }
    return false
  }
  let toolbar = UIToolbar()
  toolbar.tintColor = area.tintColor
  toolbar.items = [
    UIBarButtonItem(barButtonSystemItem: .flexibleSpace, target: nil, action: nil),
    UIBarButtonItem(
      barButtonSystemItem: .done, target: area, action: #selector(UIResponder.resignFirstResponder)),
  ]
  toolbar.sizeToFit()
  area.inputAccessoryView = toolbar
  return true
}
