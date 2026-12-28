package exact.modules.exact_clipboard

import android.content.ClipData
import android.content.ClipboardManager
import android.os.TransactionTooLargeException
import exact.android.ExactModuleContext

/** Android itself sends a clip to no other device, so it needs no `localOnly`. */
@Suppress("UNUSED_PARAMETER")
internal suspend fun writeText(
    context: ExactModuleContext,
    text: String,
    sensitive: Boolean?,
    expiresIn: Double?,
    localOnly: Boolean?,
) = write(context, ClipData.newPlainText("exact-clipboard", text), sensitive, expiresIn)

/** Runs on the worker: the system call waits for another process. */
internal fun write(context: ExactModuleContext, clip: ClipData, sensitive: Boolean?, expiresIn: Double?) {
    val app = checkNotNull(context.androidContext) { "The call has ended" }
    check(!context.stopped) { "A write needs the app in the foreground" }
    val manager = app.getSystemService(ClipboardManager::class.java)
    if (!writeClip(manager, clip, sensitive, expiresIn)) throw TransactionTooLargeException()
}
