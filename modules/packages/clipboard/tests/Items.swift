import ExactAppModules
import ExactModules
import UniformTypeIdentifiers

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

@main
struct Items {
  @MainActor static func main() throws {
    let board = ClipboardBoard.withUniqueName()
    #if os(macOS)
      defer { board.releaseGlobally() }
    #else
      defer { UIPasteboard.remove(withName: board.name) }
    #endif
    let context = ExactModuleContext()
    let writer = ExactClipboardModule(context: context)
    func call(press: Bool = true, foreground: Bool = true) -> CallContext {
      CallContext(
        sessionId: 1, generation: 2, owner: 1, requestId: 1, origin: .userGesture,
        userActivation: press, foreground: foreground)
    }
    let cards = ["One", "Two"].map {
      ClipboardItem(text: $0, type: "x-exact/card", data: "Private " + $0)
    }
    func write(_ items: [ClipboardItem], _ request: CallContext, active: Bool = true) throws {
      try ExactClipboard_WriteItemsArgs(items: items).validate()
      try writer.write(items, for: request, to: board, active: active)
    }
    try write(cards, call())
    #if os(macOS)
      let reader = NSPasteboard(name: board.name)
      let texts = reader.readObjects(forClasses: [NSString.self]) as? [String]
      precondition(texts == cards.map(\.text))
      precondition(reader.pasteboardItems?.allSatisfy { $0.types == [.string] } == true)
    #else
      let reader = UIPasteboard(name: board.name, create: false)!
      precondition(reader.strings == cards.map(\.text))
      precondition(reader.items.allSatisfy { $0.count == 1 })
    #endif
    precondition(writer.copy?.items == cards && writer.copy?.board == reader.name)
    precondition(writer.copy?.session == 1 && writer.copy?.generation == 2)
    precondition(writer.copy?.change == reader.changeCount)
    precondition(ExactClipboardModule(context: ExactModuleContext()).copy == nil)

    for excess in [
      Array(repeating: cards[0], count: 257),
      [.init(text: "A", type: "x-exact/card", data: String(repeating: "a", count: (1 << 20) + 1))],
    ] {
      do {
        try ExactClipboard_WriteItemsArgs(items: excess).validate()
        fatalError("Accepted oversized arguments")
      } catch ModuleCallError.invalidArgument {}
    }
    for (kind, text, data) in [
      ("public.text", "A", ""), ("x-exact/card", "\u{2007}", ""),
      ("x-exact/card", "A", String(repeating: "é", count: 1 << 19)),
    ] {
      do {
        try write([.init(text: text, type: kind, data: data)], call())
        fatalError("Accepted invalid copy")
      } catch ModuleCallError.custom(let code, _) {
        precondition(code == (data.isEmpty ? "INVALID_ITEMS" : "PAYLOAD_TOO_LARGE"))
      }
    }
    precondition(writer.copy?.items == cards && reader.changeCount == writer.copy?.change)
    try writer.write([.utf8PlainText: "Replacement"], for: call(), localOnly: true, to: board)
    precondition(writer.copy == nil)
    #if os(macOS)
      precondition(reader.string(forType: .string) == "Replacement")
    #else
      precondition(reader.string == "Replacement")
    #endif
    try write([.init(text: " \u{301}", type: "x-exact/card", data: "")], call())
    let change = board.changeCount
    func refused(_ request: CallContext, active: Bool = true) throws {
      do {
        try write(cards, request, active: active)
        fatalError("Copied without a live foreground press")
      } catch ModuleCallError.declaredRefusal {
        precondition(board.changeCount == change)
      }
    }
    try refused(call(press: false))
    try refused(call(foreground: false))
    try refused(call(), active: false)
    context.isLive = { false }
    try refused(call())
    context.isLive = { true }
    writer.destroy()
    precondition(writer.copy == nil)
    try refused(call())
  }
}
