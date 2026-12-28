@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android.orientation

internal const val ORIENTATION_LOCK = false

typealias OrientationActivity = ScreenActivity

internal inline fun OrientationActivity.bindOrientation(drain: () -> Unit) {}

internal inline fun OrientationActivity.exchangeOrientation(handle: Long) {}
