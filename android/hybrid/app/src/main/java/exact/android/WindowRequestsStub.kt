@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android.power

import android.content.Context

internal const val WINDOW_REQUESTS = false

typealias WindowRequestActivity = android.app.Activity

internal inline fun WindowRequestActivity.bindWindowRequests(noinline moving: () -> Boolean) {}

internal inline fun WindowRequestActivity.takeWindowRequests(handle: Long, delta: Boolean, noinline post: (Runnable) -> Unit) = 0

internal inline fun WindowRequestActivity.applyCapture(next: Int) {}

internal inline fun WindowRequestActivity.revealCapture() {}

internal inline fun Context.secureNewWindow() {}
