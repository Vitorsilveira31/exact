import UIKit

class PasteArea: PasteAreaBase {
  private let pastes = FieldPastes()

  override func canPerformAction(_ action: Selector, withSender sender: Any?) -> Bool {
    FieldPastes.offers(action, self) || super.canPerformAction(action, withSender: sender)
  }

  override func paste(_ sender: Any?) {
    if !pastes.deliver(self) { super.paste(sender) }
  }

  override func pasteAndMatchStyle(_ sender: Any?) {
    if !pastes.deliver(self, plain: true) { super.pasteAndMatchStyle(sender) }
  }
}
