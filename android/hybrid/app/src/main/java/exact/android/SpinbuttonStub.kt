@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.view.accessibility.AccessibilityNodeInfo

internal const val SPINBUTTONS = false

internal val SceneNode.hearsArrows: Boolean get() = false
internal fun SceneState.spinbuttonAround(id: Int): Int = id
internal fun SceneNode.describeSpinbutton(info: AccessibilityNodeInfo) {}
internal fun ExactCanvasView.adjustSpinbutton(node: SceneNode, action: Int): Boolean = false
