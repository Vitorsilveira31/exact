import ExactClipboardFFI
import ExactModules

extension ExactClipboardModule {
  func writeHtml(
    context call: CallContext, args: ExactClipboard_WriteHtmlArgs
  ) async throws -> String {
    let (html, text) = try await sanitized(args)
    // Some apps read HTML without a declared encoding as Latin-1.
    try write(
      [.html: #"<meta charset="utf-8">"# + html, .utf8PlainText: text], for: call,
      expiresIn: args.expiresIn, localOnly: args.localOnly)
    return html
  }
}

/// Runs off the main actor: the HTML can be long.
private nonisolated func sanitized(
  _ args: ExactClipboard_WriteHtmlArgs
) async throws -> (html: String, text: String) {
  try exactClipboardCheckSize(args.html, args.text)
  let clean = try exactClipboardSanitize(
    Array(args.html.utf8), with: exact_clipboard_sanitize_html
  ).get()
  let text = try args.text ?? exactClipboardPlainText(sanitizedHtml: clean)
  return (String(decoding: clean, as: UTF8.self), text)
}
