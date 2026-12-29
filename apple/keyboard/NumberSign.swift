import UIKit

private let minusFieldTitle: String = {
  let titles = [
    "ar": "ناقص", "bg": "Минус", "ca": "Menys", "cs": "Minus", "da": "Minus",
    "de": "Minus", "el": "Μείον", "es": "Menos", "fi": "Miinus", "fr": "Moins",
    "he": "מינוס", "hi": "ऋण", "hr": "Minus", "hu": "Mínusz", "id": "Minus",
    "it": "Meno", "ja": "マイナス", "ko": "마이너스", "ms": "Tolak", "nb": "Minus",
    "nl": "Min", "pl": "Minus", "pt": "Menos", "ro": "Minus", "ru": "Минус",
    "sk": "Mínus", "sl": "Minus", "sv": "Minus", "th": "ลบ", "tr": "Eksi",
    "uk": "Мінус", "vi": "Trừ", "zh-Hans": "减号", "zh-Hant": "減號",
  ]
  let language = Bundle.preferredLocalizations(
    from: ["en"] + titles.keys, forPreferences: Locale.preferredLanguages
  ).first
  return NSLocalizedString(
    "Minus", value: language.flatMap { titles[$0] } ?? "Minus", comment: "Insert a minus sign")
}()

extension SessionView {
  func numberSign(_ field: UITextField) -> (action: Selector, label: String)? {
    let id = UInt32(clamping: field.tag)
    guard let row: ExactSceneFieldHints = snapshot?.row(id, .fieldhints),
      row.editor_events & 64 != 0, textInputPermitsEdit(field)
    else { return nil }
    return (#selector(UITextField.insertMinus), minusFieldTitle)
  }
}

extension UITextField {
  @objc fileprivate func insertMinus() {
    guard isFirstResponder, isEnabled, markedTextRange == nil,
      let host = textInputHost, host.numberSign(self) != nil,
      let range = textInputSelection, host.acceptFieldLength(self, (range, "-"))
    else { return }
    insertText("-")
  }
}
