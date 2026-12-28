import Foundation

/// The rule of `src/link.rs` for the address of `writeUrl`. Both answer `vectors/link.json`.
func exactClipboardIsAddress(_ url: String) -> Bool {
  let rule = "\\A[A-Za-z][A-Za-z0-9+.-]*:[^\\x00-\\x20\\x7F]+\\z"
  return url.range(of: rule, options: .regularExpression) != nil
}
