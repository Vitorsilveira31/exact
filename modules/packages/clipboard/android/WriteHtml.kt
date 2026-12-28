package exact.modules.exact_clipboard

import android.content.ClipData
import android.os.TransactionTooLargeException
import exact.android.ExactModuleContext

@Suppress("UNUSED_PARAMETER")
internal suspend fun writeHtml(
    context: ExactModuleContext,
    html: String,
    text: String?,
    sensitive: Boolean?,
    expiresIn: Double?,
    localOnly: Boolean?,
): String {
    val clean = try {
        ExactClipboardSanitizer.sanitizeHtml(html.toByteArray())
    } catch (refusal: IllegalArgumentException) {
        throw if (refusal.message == "PAYLOAD_TOO_LARGE") TransactionTooLargeException() else refusal
    }
    val plain = text ?: ExactClipboardSanitizer.plainText(clean).decodeToString()
    val markup = clean.decodeToString()
    write(context, ClipData.newHtmlText("exact-clipboard-html", plain, markup), sensitive, expiresIn)
    return markup
}
