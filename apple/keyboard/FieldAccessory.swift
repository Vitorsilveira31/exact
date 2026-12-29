import UIKit

extension UITextField {
  @objc fileprivate func submitFromAccessory() {
    guard isFirstResponder else { return }
    _ = (textInputHost as UITextFieldDelegate? ?? delegate)?.textFieldShouldReturn?(self)
  }
}
extension SessionView {
  @inline(__always) private func numberSign<T>(_ field: T) -> (action: Selector, label: String)? {
    nil
  }
  @objc func textFieldShouldBeginEditing(_ field: UITextField) -> Bool {
    _ = updateFieldAccessory(field, refreshing: false)
    return true
  }
  func updateFieldAccessory(_ field: UITextField, refreshing: Bool) -> Bool {
    if refreshing && !field.isFirstResponder {
      return false
    }
    let id = UInt32(clamping: field.tag)
    let submits = (snapshot?.node(id)?.flags ?? 0) & SceneFlag.fieldSubmit != 0
    let sign = field.keyboardType == .decimalPad ? numberSign(field) : nil
    let pad = [.numberPad, .decimalPad, .phonePad].contains(field.keyboardType)
    let padSubmit = field.traitCollection.userInterfaceIdiom == .phone && pad && submits
    guard field.inputView == nil, field.textContentType != .oneTimeCode, sign != nil || padSubmit
    else {
      guard field.inputAccessoryView != nil else { return false }
      field.inputAccessoryView = nil
      return true
    }
    let title = nextFieldTitle.flatMap { field.returnKeyType == .next ? $0 : nil }
    var action: Selector { #selector(UITextField.submitFromAccessory) }
    func submitButton() -> UIBarButtonItem {
      guard let title else {
        return UIBarButtonItem(barButtonSystemItem: .done, target: field, action: action)
      }
      let button = UIBarButtonItem(title: title, style: .plain, target: field, action: action)
      button.accessibilityLabel = title
      return button
    }
    // The keyboard window does not inherit the field's accent color.
    if let accessory = field.inputAccessoryView as? UIToolbar,
      accessory.items?.first?.action == sign?.action,
      (accessory.items?.last?.action == action) == padSubmit
    {
      if accessory.tintColor != field.tintColor { accessory.tintColor = field.tintColor }
      if nextFieldTitle != nil, var items = accessory.items,
        let item = items.last, item.action == action, item.title != title
      {
        items[items.count - 1] = submitButton()
        accessory.items = items
      }
      return false
    }
    let toolbar = UIToolbar()
    toolbar.tintColor = field.tintColor
    var items = [UIBarButtonItem]()
    if let sign {
      let button = UIBarButtonItem(title: "−", style: .plain, target: field, action: sign.action)
      button.accessibilityLabel = sign.label
      items.append(button)
    }
    if padSubmit {
      items.append(.init(barButtonSystemItem: .flexibleSpace, target: nil, action: nil))
      items.append(submitButton())
    }
    toolbar.items = items
    toolbar.sizeToFit()
    field.inputAccessoryView = toolbar
    return true
  }
}
