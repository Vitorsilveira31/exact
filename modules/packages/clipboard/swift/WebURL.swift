import ExactModules
import Foundation

#if os(macOS)
  import AppKit
#else
  import UIKit
  import UniformTypeIdentifiers
#endif

extension ExactClipboardModule {
  func hasProbableWebURL(
    context _: CallContext, args _: ExactClipboard_HasProbableWebURLArgs
  ) async throws -> Bool {
    try await holdsWebURL()
  }
}

/// Asks about the first item that `readText` can answer from. The system tells an app an item's
/// types, and whether its text looks like an address, without the person's permission.
///
/// It finds no address in an item that has a URL and no text, as some apps copy a link.
private func holdsWebURL() async throws -> Bool {
  #if os(macOS)
    let items = (NSPasteboard.general.pasteboardItems ?? []).filter {
      !$0.types.contains(.fileURL) && ($0.types.contains(.string) || $0.types.contains(.URL))
    }
    guard let item = items.first else { return false }
    guard item.types.contains(.string) else { return true }
    if #available(macOS 15.4, *) {
      return try await item.detectedPatterns(for: [\.probableWebURL]).contains(\.probableWebURL)
    }
    // These versions let an app read the text without telling the person.
    let text = item.string(forType: .string) ?? ""
    let links = try NSDataDetector(types: NSTextCheckingResult.CheckingType.link.rawValue)
    // A plain email address is no web address, but the detector makes a `mailto:` URL of it.
    return links.matches(in: text, range: NSRange(text.startIndex..., in: text)).contains {
      $0.url?.scheme != "mailto" || (text as NSString).substring(with: $0.range).contains(":")
    }
  #else
    let board = UIPasteboard.general
    func items(with type: UTType) -> IndexSet {
      board.itemSet(withPasteboardTypes: [type.identifier]) ?? []
    }
    let texts = items(with: .plainText)
    let readable = texts.union(items(with: .url)).subtracting(items(with: .fileURL))
    guard let item = readable.first else { return false }
    guard texts.contains(item) else { return true }
    return try await withCheckedThrowingContinuation { reply in
      board.detectPatterns(for: [\.probableWebURL], inItemSet: nil) { found in
        // Another app can change the clipboard meanwhile.
        reply.resume(
          with: found.map { $0.indices.contains(item) && $0[item].contains(\.probableWebURL) })
      }
    }
  #endif
}
