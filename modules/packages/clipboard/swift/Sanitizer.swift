// The seam to the one Rust sanitizer over its C ABI (`include/exact_clipboard.h`).

import ExactClipboardFFI
import ExactModules

/// Runs one shared Rust sanitizer over `input`, answering its bytes or its wire code.
func exactClipboardSanitize(
  _ input: [UInt8],
  with sanitize: (UnsafePointer<UInt8>?, Int, UnsafeMutablePointer<ExactClipboardBuffer>?) ->
    Int32
) -> Result<[UInt8], ExactClipboardRefusal> {
  var buffer = ExactClipboardBuffer(ptr: nil, len: 0)
  let status = input.withUnsafeBufferPointer { raw in
    sanitize(raw.baseAddress, raw.count, &buffer)
  }
  defer { exact_clipboard_buffer_free(&buffer) }
  guard status == 0 else {
    return .failure(
      ExactClipboardRefusal(code: String(cString: exact_clipboard_status_code(status))))
  }
  guard let ptr = buffer.ptr else {
    return .success([])
  }
  return .success(Array(UnsafeBufferPointer(start: ptr, count: buffer.len)))
}

func exactClipboardPlainText(sanitizedHtml html: [UInt8]) throws -> String {
  switch exactClipboardSanitize(html, with: exact_clipboard_plain_text) {
  case .success(let bytes):
    return String(decoding: bytes, as: UTF8.self)
  case .failure(let refusal):
    throw ModuleCallError.custom(code: "SANITIZE_FAILED", message: refusal.code)
  }
}

/// A sanitizer refusal, named by the wire code the Rust sanitizer gives it.
struct ExactClipboardRefusal: Error, Sendable, Equatable {
  let code: String
}
