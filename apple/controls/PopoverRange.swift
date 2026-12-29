import UIKit

@MainActor func popoverFragment(_ box: CGRect, _ view: UIView, _ window: UIView) -> CGRect? {
  guard let input = view as? UITextInput, input.isSecureTextEntry != true,
    let start = Int(exactly: box.origin.x), let end = Int(exactly: box.origin.y),
    start >= 0, end > start,
    let text = (view as? UITextView)?.text ?? (view as? UITextField)?.text,
    end <= text.utf16.count,
    !CFStringIsSurrogateLowCharacter((text as NSString).character(at: start)),
    end == text.utf16.count
      || !CFStringIsSurrogateLowCharacter((text as NSString).character(at: end)),
    let first = input.position(from: input.beginningOfDocument, offset: start),
    let last = input.position(from: input.beginningOfDocument, offset: end),
    input.offset(from: input.beginningOfDocument, to: first) == start,
    input.offset(from: input.beginningOfDocument, to: last) == end,
    let range = input.textRange(from: first, to: last)
  else { return nil }
  for part in input.selectionRects(for: range) {
    guard !part.rect.isEmpty else { continue }
    let local = view.convert(part.rect, from: input.textInputView)
    let clip = local.intersection(view.bounds)
    if let visible = DialogHost.visibleRect(clip, of: view, in: window) { return visible.0 }
  }
  return nil
}

extension AnchoredPanel {
  @objc fileprivate func editedRangeSource() { reposition() }
}

@MainActor @discardableResult func watchPopoverEdits(_ panel: AnchoredPanel, _ view: UIView?)
  -> UIView?
{
  let center = NotificationCenter.default
  guard let view else {
    center.removeObserver(panel, name: UITextView.textDidChangeNotification, object: nil)
    center.removeObserver(panel, name: UITextField.textDidChangeNotification, object: nil)
    return nil
  }
  guard (panel.opener as? RectOpener)?.isRange == true else { return nil }
  let event =
    view is UITextView
    ? UITextView.textDidChangeNotification : UITextField.textDidChangeNotification
  center.addObserver(
    panel, selector: #selector(AnchoredPanel.editedRangeSource), name: event, object: view)
  return (view as? UITextField)?.textInputView
}
