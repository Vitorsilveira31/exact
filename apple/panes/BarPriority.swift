import UIKit

@MainActor func applyBarPriority(_ item: UIBarButtonItem, _ flags: UInt32) {
  if #available(iOS 27.0, *) {
    item.visibilityPriority =
      switch flags >> 21 & 3 {
      case 1: .low
      case 2: .high
      default: .standard
      }
  }
}
