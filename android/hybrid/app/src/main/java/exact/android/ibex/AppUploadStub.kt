@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

import android.content.Context

internal const val APP_UPLOAD = false

internal inline fun appUploadClient(context: Context): Nothing = error("this app sends no files")
