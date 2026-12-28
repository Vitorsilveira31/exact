import UIKit

@MainActor func applyBarAxis(_ item: UIBarButtonItem, _ flags: UInt32) {
  guard #available(iOS 27.1, *) else { return }
  item.axisBehavior =
    switch flags >> 18 & 3 {
    case 1: .horizontalOnly
    case 2: .verticalPreferred
    default: .automatic
    }
}
