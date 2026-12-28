@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

import android.content.Context

internal const val APP_HTTP = false

internal inline fun installAppHttp(handle: Long, context: Context, waker: AuthFenceWaker) {}

internal inline fun wakeAppHttp(handle: Long, nowMs: Long): Boolean = false
