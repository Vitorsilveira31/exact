@file:Suppress("UNUSED_PARAMETER", "NOTHING_TO_INLINE")
package exact.android

import android.view.View

internal const val PINCHES = false

internal inline fun pinchInPage(kind: Int, sample: String, canvas: View, anchorX: Float, anchorY: Float) = sample
