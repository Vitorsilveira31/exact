import AppKit

extension NSPasteboard.PasteboardType {
  static let exactLocalItem = Self("org.exact.session-item")
}

func macDragTypes(_ types: [NSPasteboard.PasteboardType]) -> [NSPasteboard.PasteboardType] {
  [.exactLocalItem] + types
}

func markPrivateDrag(_ item: NSPasteboardItem) -> Bool {
  item.setData(Data(), forType: .exactLocalItem)
}
