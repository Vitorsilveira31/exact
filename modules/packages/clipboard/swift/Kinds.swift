import ExactModules
import Foundation
import UniformTypeIdentifiers

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

extension ExactClipboardModule {
  func clipboardKinds(context _: CallContext) -> AsyncStream<ClipboardKinds> {
    let (stream, reader) = AsyncStream<ClipboardKinds>.makeStream(
      bufferingPolicy: .bufferingNewest(1))
    let follower = ClipboardFollower(reader)
    reader.onTermination = { _ in Task { @MainActor in follower.stop() } }
    return stream
  }
}

/// Sends the kinds now and when they differ, until the page leaves. The system tells them
/// without the person's permission.
@MainActor
private final class ClipboardFollower: NSObject {
  private let reader: AsyncStream<ClipboardKinds>.Continuation
  private var last: ClipboardKinds?
  #if os(macOS)
    private var count: Int?
  #endif

  init(_ reader: AsyncStream<ClipboardKinds>.Continuation) {
    self.reader = reader
    super.init()
    #if os(macOS)
      // macOS does not report a change of the clipboard.
      let moments = [
        NSApplication.didBecomeActiveNotification, NSMenu.didBeginTrackingNotification,
      ]
    #else
      let moments = [
        UIApplication.didBecomeActiveNotification, UIPasteboard.changedNotification,
      ]
    #endif
    for moment in moments {
      NotificationCenter.default.addObserver(
        self, selector: #selector(look), name: moment, object: nil)
    }
    look()
  }

  func stop() {
    NotificationCenter.default.removeObserver(self)
  }

  @objc private func look() {
    #if os(macOS)
      let now = NSPasteboard.general.changeCount
      guard now != count else { return }
      count = now
    #endif
    let kinds = Self.kinds()
    guard kinds != last else { return }
    last = kinds
    reader.yield(kinds)
  }

  /// `text` tells what `readText` finds: an address counts, and a copied file does not.
  private static func kinds() -> ClipboardKinds {
    #if os(macOS)
      let items = (NSPasteboard.general.pasteboardItems ?? []).map(\.types)
      let types = items.joined()
      return ClipboardKinds(
        text: items.contains {
          !$0.contains(.fileURL) && ($0.contains(.string) || $0.contains(.URL))
        },
        url: types.contains(.URL) || types.contains(.fileURL),
        html: types.contains(.html),
        image: types.contains { UTType($0.rawValue)?.conforms(to: .image) == true })
    #else
      let board = UIPasteboard.general
      func items(with type: UTType) -> IndexSet {
        board.itemSet(withPasteboardTypes: [type.identifier]) ?? []
      }
      let readable = items(with: .plainText).union(items(with: .url))
        .subtracting(items(with: .fileURL))
      return ClipboardKinds(
        text: !readable.isEmpty,
        url: board.hasURLs, html: !items(with: .html).isEmpty, image: board.hasImages)
    #endif
  }
}
