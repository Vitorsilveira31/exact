@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.view.View

// KEYFRAMES guards each call.
internal const val KEYFRAMES = false

internal fun playKeyframes(handle: Long, key: Long, wire: String?, now: Double, still: Boolean) = false
internal fun keyframeFill(handle: Long, key: Long, resting: Int) = resting
internal fun watchAnimators(changed: () -> Unit): Any? = null
internal fun GestureController.showsKeyframes(view: View, node: SceneNode) = true
