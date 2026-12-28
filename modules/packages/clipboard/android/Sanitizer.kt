package exact.modules.exact_clipboard

/** `src/ffi.rs`'s `Java_exact_modules_exact_1clipboard_ExactClipboardSanitizer_*` symbols. */
object ExactClipboardSanitizer {
    /** UTF-8 HTML in and out; throws `IllegalArgumentException` with the wire code. */
    @JvmStatic
    external fun sanitizeHtml(input: ByteArray): ByteArray

    /** The plain-text alternative of the UTF-8 bytes returned by [sanitizeHtml]. */
    @JvmStatic
    external fun plainText(clean: ByteArray): ByteArray

    /** PNG/APNG in, the kept chunks out; throws `IllegalArgumentException` with the wire code. */
    @JvmStatic
    external fun sanitizePng(input: ByteArray): ByteArray
}
