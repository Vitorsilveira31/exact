import ExactAppModules
import ExactModules
import Foundation
import UniformTypeIdentifiers

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

/// Only a provider that links writeItems retains a private copy.
final class ExactClipboardModule: ExactModule {
  struct Copy {
    let session: UInt64
    let generation: UInt64
    let board: ClipboardBoard.Name
    let change: Int
    let items: [ClipboardItem]
  }

  private(set) var copy: Copy?
  private var destroyed = false

  override func destroy() {
    destroyed = true
    discardCopy()
  }

  func discardCopy() {
    copy = nil
  }

  func writeItems(context call: CallContext, args: ExactClipboard_WriteItemsArgs) async throws
    -> Bool
  {
    try write(args.items, for: call, to: .general, active: Self.appIsActive)
    return true
  }

  func write(
    _ items: [ClipboardItem], for call: CallContext, to board: ClipboardBoard, active: Bool
  ) throws {
    try Task.checkCancellation()
    guard !destroyed, active, call.foreground, call.userActivation, context.isLive?() != false
    else {
      throw ModuleCallError.declaredRefusal(reason: "Copy needs a live foreground gesture")
    }
    let large = ModuleCallError.custom(
      code: "PAYLOAD_TOO_LARGE", message: "Copy at most 1 MiB in total")
    let invalid = ModuleCallError.custom(
      code: "INVALID_ITEMS", message: "Give each item readable text and an x-exact/ type")
    guard !items.isEmpty else { throw invalid }
    var remaining = 1 << 20
    for item in items {
      remaining -= item.text.utf8.count + item.type.utf8.count + item.data.utf8.count
      guard remaining >= 0 else { throw large }
      let name = item.type.utf8.dropFirst(8)
      guard item.type.utf8.starts(with: "x-exact/".utf8), !name.isEmpty,
        name.allSatisfy({
          (48...57).contains($0) || (65...90).contains($0)
            || (97...122).contains($0) || "-._+".utf8.contains($0)
        }),
        !item.text.unicodeScalars.allSatisfy({ $0.properties.isWhitespace })
      else { throw invalid }
    }

    #if os(macOS)
      let failure = ModuleCallError.custom(
        code: "PASTEBOARD_WRITE_FAILED", message: "The pasteboard refused the items")
      let publicItems = try items.map { item in
        let result = NSPasteboardItem()
        guard result.setString(item.text, forType: .string) else { throw failure }
        return result
      }
      let change = board.clearContents()
      guard board.writeObjects(publicItems), board.changeCount == change else { throw failure }
    #else
      board.setItems(items.map { [UTType.utf8PlainText.identifier: $0.text] })
      let change = board.changeCount
    #endif
    copy = Copy(
      session: call.sessionId, generation: call.generation, board: board.name,
      change: change, items: items)
  }
}
