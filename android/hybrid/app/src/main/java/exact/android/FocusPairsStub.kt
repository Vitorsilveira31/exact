@file:Suppress("UNUSED_PARAMETER", "NOTHING_TO_INLINE", "UnusedReceiverParameter")
package exact.android

import android.view.View

internal const val FOCUS_PAIRS = false

internal inline fun focusPairs(page: View, scene: SceneState, canvas: ExactCanvasView?): Nothing? = null
internal inline fun Nothing?.pair(id: Int, gen: Int, focused: Boolean, send: (other: String) -> Unit) = send("")
