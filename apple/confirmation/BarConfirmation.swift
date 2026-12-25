import UIKit

@MainActor
func applyBarConfirmation(_ item: UIBarButtonItem, _ scene: Snapshot, _ id: UInt32) -> Bool {
  guard let row: ExactSceneChromeItem = scene.row(id, .chromeitem) else { return false }
  let role = barRole(row.flags)
  // In the overflow menu UIKit gives its own button its own word, whatever the app calls it.
  if let role, item.title == nil, item.menu == nil, let name = item.accessibilityLabel,
    name != role.word
  {
    item.menuRepresentation = UIAction(
      title: name, attributes: item.isEnabled ? [] : .disabled
    ) { [weak item] _ in item?.primaryAction?.performWithSender(nil, target: nil) }
  }
  guard row.flags & (1 << 12) != 0 || role?.item == .done else { return false }
  if #available(iOS 26, *) {
    if item.style != .prominent { item.style = .prominent }
  } else {
    item.style = .done
  }
  return true
}

/// UIKit's button and word for an item's system role (LLP 1172.023.000 R10).
@MainActor func barRole(_ flags: UInt32) -> (item: UIBarButtonItem.SystemItem, word: String)? {
  let (item, key): (UIBarButtonItem.SystemItem, String)
  switch flags >> 13 & 3 {
  case 1: (item, key) = (.close, "Close")
  case 2: (item, key) = (.cancel, "Cancel")
  case 3: (item, key) = (.done, "Done")
  default: return nil
  }
  let kit = Bundle(for: UINavigationBar.self)
  return (item, kit.localizedString(forKey: key, value: nil, table: nil))
}
