package exact.modules.exact_clipboard

import android.content.ClipData
import android.content.ClipboardManager
import android.os.Build

/**
 * What a clip may take of the 1 MB buffer that a process has for all its Binder transactions. A
 * larger one fails inside the system call.
 * https://developer.android.com/reference/android/os/TransactionTooLargeException
 */
private const val MAX_CLIP_BYTES = 1_000_000

/**
 * Android 10 parcels UTF-16. Later versions parcel what JNI's `GetStringUTFLength` counts: two bytes
 * for NUL and four for a surrogate pair. A text from Rust has no surrogate without its partner.
 */
private fun sentBytes(text: CharSequence?): Int {
    if (text == null) return 0
    if (text.length > MAX_CLIP_BYTES) return MAX_CLIP_BYTES + 1
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) return text.length * 2
    var bytes = 0
    for (c in text) {
        bytes += when {
            c.code in 1..127 -> 1
            c.code in 0..2047 || c.isSurrogate() -> 2
            else -> 3
        }
    }
    return bytes
}

/** Replaces the clipboard's content, or answers false without a call when the clip is too large. */
internal fun writeClip(manager: ClipboardManager, clip: ClipData): Boolean {
    val item = clip.getItemAt(0)
    // Each UTF-16 unit takes at most three bytes. Small copies need no scan.
    val units = (item.text?.length ?: 0).toLong() + (item.htmlText?.length ?: 0)
    if (units > MAX_CLIP_BYTES / 3 && sentBytes(item.text) + sentBytes(item.htmlText) > MAX_CLIP_BYTES) return false
    manager.setPrimaryClip(clip)
    return true
}

internal fun writeClipboardText(manager: ClipboardManager, text: String): Boolean =
    writeClip(manager, ClipData.newPlainText("exact-clipboard", text))
