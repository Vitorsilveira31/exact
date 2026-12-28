import ExactModules
import Foundation
import os

#if os(macOS)
  import AppKit
#else
  import UIKit
  import UniformTypeIdentifiers
#endif

extension ExactClipboardModule {
  func readText(
    context call: CallContext, args _: ExactClipboard_ReadTextArgs
  ) async throws -> ClipboardText {
    let cancelled = OSAllocatedUnfairLock(initialState: false)
    // The read waits for the app that copied the text, and on iOS for the person's permission.
    let text = try await withTaskCancellationHandler {
      try await withCheckedThrowingContinuation { reply in
        DispatchQueue.global(qos: .userInitiated).async {
          reply.resume(
            with: Result {
              // The person would be asked for a page that is gone.
              if cancelled.withLock({ $0 }) {
                throw ModuleCallError.cancelled(requestId: call.requestId)
              }
              return try firstText()
            })
        }
      }
    } onCancel: {
      cancelled.withLock { $0 = true }
    }
    guard (text?.utf8.count ?? 0) <= 1 << 20 else {
      throw ModuleCallError.custom(
        code: "PAYLOAD_TOO_LARGE", message: "The clipboard holds more than 1 MiB of text")
    }
    return ClipboardText(text: text)
  }
}

/// The first text that is not empty, or the first web address of an app that offers it only as a
/// URL. A copied file has a type of its own, and can also offer its name or contents as text.
///
/// The types can be read without permission, so text that is offered and then withheld was denied.
private func firstText() throws -> String? {
  let withheld = ModuleCallError.permissionDenied(detail: "The clipboard's text was withheld")
  #if os(macOS)
    var denied = false
    for item in NSPasteboard.general.pasteboardItems ?? []
    where !item.types.contains(.fileURL) {
      for type in [NSPasteboard.PasteboardType.string, .URL] where item.types.contains(type) {
        guard let text = item.string(forType: type) else {
          denied = true
          continue
        }
        if !text.isEmpty, type == .string || URL(string: text)?.isFileURL != true { return text }
      }
    }
    if denied { throw withheld }
    return nil
  #else
    let board = UIPasteboard.general
    let files = board.itemSet(withPasteboardTypes: [UTType.fileURL.identifier]) ?? []
    // iOS asks the person at the first read, so read nothing when there is no text.
    guard board.hasStrings, files.count < board.numberOfItems else { return nil }
    // These include the address of an item that has only a URL.
    guard let texts = board.strings, !texts.isEmpty else { throw withheld }
    return texts.first { !$0.isEmpty }
  #endif
}
