// Runs the clipboard adapter's sanitizer seam (`exactClipboardSanitize` in
// `Sanitizer.swift`) over a cases file and reports every answer that differs.
// Each line: `html|png <input hex> =<output hex>` or `html|png <input hex> !<wire code>`.
// `link <address hex> =` or `link <address hex> !INVALID_URL` asks `Address.swift`.
// An HTML line can end with a fourth field, the expected plain text as =<hex>.
// Prints `ran <n> mismatches <m>` and exits nonzero on any mismatch.

import AppKit
import ExactClipboardFFI
import ExactModules
import Foundation

func bytes(fromHex text: Substring) -> [UInt8] {
  var out: [UInt8] = []
  var index = text.startIndex
  while index < text.endIndex {
    let next = text.index(index, offsetBy: 2)
    out.append(UInt8(text[index..<next], radix: 16)!)
    index = next
  }
  return out
}

// AppKit takes Data?. This test-only overload intercepts the adapter's nonoptional Data.
extension NSPasteboard {
  @discardableResult
  func setData(_ data: Data, forType type: PasteboardType) -> Bool {
    guard name.rawValue.hasPrefix("refuse-png-") else {
      return setData(Optional(data), forType: type)
    }
    clearContents()
    precondition(setString("newer copy", forType: .string))
    return false
  }
}

@MainActor
func checkWritePng(_ input: [UInt8], clean: [UInt8]) async throws {
  let context = CallContext(
    sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .userGesture,
    userActivation: true, foreground: true)
  for refused in [false, true] {
    let name = (refused ? "refuse-png-" : "accept-png-") + UUID().uuidString
    let board = NSPasteboard(name: .init(name))
    defer { board.releaseGlobally() }
    let session = ExactClipboardSession(pasteboardName: name)
    let initial = board.changeCount
    do {
      try await session.writePng(context: context, args: .init(png: input))
      guard !refused else {
        print("writePng reported success after setData returned false")
        exit(1)
      }
      precondition(board.data(forType: .png) == Data(clean))
    } catch ModuleCallError.custom("PASTEBOARD_WRITE_FAILED", _) where refused {
      precondition(board.string(forType: .string) == "newer copy")
      precondition(board.changeCount == initial + 2)
    }
  }
}

let cases = try! String(contentsOfFile: CommandLine.arguments[1], encoding: .utf8)
var ran = 0
var mismatches = 0
for line in cases.split(separator: "\n") {
  let fields = line.split(separator: " ", omittingEmptySubsequences: false)
  let input = bytes(fromHex: fields[1])
  if fields[0] == "link" {
    let url = String(decoding: input, as: UTF8.self)
    ran += 1
    if exactClipboardIsAddress(url) != (fields[2] == "=") {
      mismatches += 1
      print("case \(ran) (link): \(url)")
    }
    continue
  }
  let result =
    fields[0] == "html"
    ? exactClipboardSanitize(input, with: exact_clipboard_sanitize_html)
    : exactClipboardSanitize(input, with: exact_clipboard_sanitize_png)
  var answer: String
  switch result {
  case .success(let clean):
    if fields[0] == "png" { try await checkWritePng(input, clean: clean) }
    answer = "=" + clean.map { String(format: "%02x", $0) }.joined()
    if fields.count == 4 {
      let plain = try exactClipboardPlainText(sanitizedHtml: clean)
      answer += " =" + plain.utf8.map { String(format: "%02x", $0) }.joined()
    }
  case .failure(let refusal):
    answer = "!" + refusal.code
  }
  ran += 1
  if answer != fields.dropFirst(2).joined(separator: " ") {
    mismatches += 1
    print("case \(ran) (\(fields[0])): answered \(answer)")
  }
}
print("ran \(ran) mismatches \(mismatches)")
exit(mismatches == 0 ? 0 : 1)
