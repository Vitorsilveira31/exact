@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.text.StaticLayout
import java.nio.ByteBuffer

// HOVER_LOOK guards each call.
internal const val HOVER_LOOK = false
typealias HoverHost = PressHost
internal typealias HoverLayout = NodeViewLayout
// The stub of a press already gives Unit functions with these names.
internal typealias HoverFeedback = Boolean

internal fun SceneState.removeHover(node: SceneNode) {}
internal fun SceneState.readHover(node: SceneNode, buf: ByteBuffer) {}
internal fun StaticLayout.showsInk(color: Int) = true

internal fun hoverFeedback(view: ExactCanvasView, scene: SceneState, moved: (Boolean) -> Unit) = false
internal fun HoverFeedback.sceneUpdated() {}
internal fun HoverFeedback.clear() {}
internal fun HoverFeedback.follow() {}
internal fun HoverFeedback.beginDraw() {}
internal fun HoverFeedback.endDraw() {}
internal fun HoverFeedback.repaints(node: SceneNode) = false
internal fun HoverFeedback.visual(id: Int, base: GestureController.TransformState?) = base
