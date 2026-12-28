@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.view.accessibility.AccessibilityNodeInfo
import java.nio.ByteBuffer

internal const val ELEMENT_ACTIONS = false
internal typealias ElementActionOwner = ContextOwner

internal fun SceneState.readElementActions(node: SceneNode, buf: ByteBuffer) {}
internal fun SceneState.forgetElementActions(node: SceneNode) {}
internal fun SceneState.offerElementActions(info: AccessibilityNodeInfo, owner: SceneNode, view: ExactCanvasView) {}
internal fun SceneState.elementActionButton(owner: SceneNode, action: Int, view: ExactCanvasView): SceneNode? = null
