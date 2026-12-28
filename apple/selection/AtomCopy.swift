import UIKit

extension SelectableParagraph {
  /// A pill is copied as the source it stands for.
  override func copy(_ sender: Any?) {
    guard textStorage.containsAttachments(in: selectedRange) else { return super.copy(sender) }
    UIPasteboard.general.string = atomSource(textStorage, selectedRange)
  }
}

func paragraphLabel(_ text: NSAttributedString, _ index: Int) -> String? {
  (text.attribute(.attachment, at: index, effectiveRange: nil) as? AtomPill)?.label
}
