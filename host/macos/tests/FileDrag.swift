import AppKit

// AppKit makes the drag itself. This one carries files on a private pasteboard.
@MainActor final class FileDrag: NSObject, @preconcurrency NSDraggingInfo {
  var draggingDestinationWindow: NSWindow?
  var draggingSequenceNumber = 0
  var draggingSource: Any?
  var draggingSourceOperationMask = NSDragOperation.copy
  var draggingLocation = NSPoint(x: 10, y: 20)
  private let board = NSPasteboard.withUniqueName()
  private(set) var reads = 0
  var draggingPasteboard: NSPasteboard {
    reads += 1
    return board
  }
  var draggedImageLocation: NSPoint { draggingLocation }
  var draggedImage: NSImage? { nil }
  var animatesToDestination = false
  var numberOfValidItemsForDrop = 1
  var draggingFormation = NSDraggingFormation.default
  let springLoadingHighlight = NSSpringLoadingHighlight.none
  func slideDraggedImage(to screenPoint: NSPoint) {}
  override func namesOfPromisedFilesDropped(atDestination dropDestination: URL) -> [String]? { nil }
  func enumerateDraggingItems(
    options: NSDraggingItemEnumerationOptions, for view: NSView?, classes: [AnyClass],
    searchOptions: [NSPasteboard.ReadingOptionKey: Any],
    using block: (NSDraggingItem, Int, UnsafeMutablePointer<ObjCBool>) -> Void
  ) {}
  func resetSpringLoading() {}

  func offer(_ urls: [URL]) {
    draggingSequenceNumber += 1
    board.clearContents()
    precondition(board.writeObjects(urls as [NSURL]))
  }

  /// Items with these file URLs as they stand. An item with none carries text.
  func offer(strings: [String?]) {
    draggingSequenceNumber += 1
    board.clearContents()
    let items = strings.map { string in
      let item = NSPasteboardItem()
      item.setString(string ?? "text", forType: string == nil ? .string : .fileURL)
      return item
    }
    precondition(board.writeObjects(items))
  }
}
