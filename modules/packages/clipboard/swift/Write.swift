import ExactModules
import Foundation
import UniformTypeIdentifiers

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

/// Refuses a text over 64 MiB, the limit on every host (`MAX_CLIPBOARD_BYTES` in
/// `src/sanitize.rs`). Each call asks before it copies or converts its texts.
nonisolated func exactClipboardCheckSize(_ texts: String?...) throws {
  guard texts.allSatisfy({ ($0?.utf8.count ?? 0) <= 64 << 20 }) else {
    throw ModuleCallError.custom(
      code: "PAYLOAD_TOO_LARGE", message: "A copy holds at most 64 MiB of text")
  }
}

extension ExactClipboardModule {
  /// Replaces the clipboard with one item: the link, then the other forms, the richest first.
  /// `expiresIn` is in milliseconds. macOS has no expiry, and its build refuses the option.
  func write(
    link: URL? = nil, _ forms: KeyValuePairs<UTType, String>, for call: CallContext,
    expiresIn: Double? = nil, localOnly: Bool? = nil
  ) throws {
    try Task.checkCancellation()
    #if os(macOS)
      let inFront = NSApp.isActive
    #else
      let inFront = UIApplication.shared.applicationState == .active
    #endif
    guard call.foreground, inFront || call.userActivation else {
      throw ModuleCallError.declaredRefusal(reason: "A copy needs the app in front")
    }
    #if os(macOS)
      let item = NSPasteboardItem()
      let taken =
        link.map { item.setString($0.absoluteString, forType: .URL) } != false
        && forms.allSatisfy { item.setString($1, forType: .init($0.identifier)) }
      let board = NSPasteboard.general
      // The board is cleared only once the item holds every form.
      if taken { board.prepareForNewContents(with: localOnly == true ? .currentHostOnly : []) }
      guard taken, board.writeObjects([item]) else {
        throw ModuleCallError.custom(
          code: "PASTEBOARD_WRITE_FAILED", message: "The pasteboard refused the copy")
      }
    #else
      var options: [UIPasteboard.OptionsKey: Any] = [.localOnly: localOnly == true]
      if let expiresIn {
        guard expiresIn > 0 else {
          throw ModuleCallError.invalidArgument(field: "expiresIn", detail: "Not above zero")
        }
        options[.expirationDate] = Date(timeIntervalSinceNow: expiresIn / 1000)
      }
      var item: [String: Any] = [:]
      if let link { item[UTType.url.identifier] = link }
      for (type, text) in forms { item[type.identifier] = text }
      UIPasteboard.general.setItems([item], options: options)
    #endif
  }
}
