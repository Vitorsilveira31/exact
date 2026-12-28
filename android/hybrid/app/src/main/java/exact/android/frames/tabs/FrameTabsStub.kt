package exact.android

import android.os.Message
import android.webkit.WebView

@Suppress("UNUSED_PARAMETER")
internal fun prepareTab(
    web: WebView, page: FrameDocument, hear: (String, String, (String) -> Unit) -> Unit,
): String? = "This build has no iframe partitions or messages. Build the app again."
    .takeIf { page.partition.isNotEmpty() || page.origins.isNotEmpty() }

@Suppress("UNUSED_PARAMETER")
internal fun saveTab(page: FrameDocument) = Unit

@Suppress("UNUSED_PARAMETER")
internal fun windowOf(tab: WebView, page: FrameDocument, asked: Message, open: (String?) -> Unit): WebView? = null

@Suppress("UNUSED_PARAMETER")
internal fun clearTab(page: FrameDocument, done: () -> Unit) = Unit
