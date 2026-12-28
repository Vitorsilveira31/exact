@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.widget.OverScroller

// SCROLL_DRAGS guards each call.
internal const val SCROLL_DRAGS = false
internal typealias ScrollDrags = Unit

internal fun scrollDrags(view: ExactCanvasView, scene: SceneState) = Unit
internal fun ScrollDrags.began(node: SceneNode) {}
internal fun ScrollDrags.ended(across: Boolean = false, velocity: Float = 0f, fling: OverScroller? = null) {}
