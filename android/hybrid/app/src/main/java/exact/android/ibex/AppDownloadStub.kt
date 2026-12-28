@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

import android.content.Context

internal const val APP_DOWNLOAD = false

internal inline fun appDownloadClient(context: Context, client: Any): Nothing =
    error("this app saves no reply in a file")
