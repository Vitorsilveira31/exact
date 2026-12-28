@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER", "UnusedReceiverParameter")
package exact.android

import android.view.View
import android.view.WindowInsets

internal const val DISPLAY_CORNER = false
internal typealias CornerInsets = Any

internal inline fun CornerInsets.readCorner(insets: WindowInsets, density: Float) = false
internal inline fun CornerInsets.readCorner(view: View, insets: WindowInsets, density: Float) = false
internal inline fun CornerInsets.sendCorner(handle: Long, nowMs: Long) = Unit
